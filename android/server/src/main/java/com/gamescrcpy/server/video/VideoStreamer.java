package com.gamescrcpy.server.video;

import com.gamescrcpy.protocol.Enums.ErrorCode;
import com.gamescrcpy.protocol.Enums.NoticeLevel;
import com.gamescrcpy.protocol.Media;
import com.gamescrcpy.protocol.Messages.VideoSessionInfo;
import com.gamescrcpy.server.Log;
import com.gamescrcpy.server.MediaClock;
import com.gamescrcpy.server.device.DisplaySnapshot;
import com.gamescrcpy.server.device.EncoderCatalog.Encoder;
import java.io.IOException;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicLong;

public final class VideoStreamer implements Runnable {

    static final long FIRST_FRAME_TIMEOUT_NANOS = TimeUnit.SECONDS.toNanos(2);
    static final long SOFTWARE_FIRST_FRAME_FACTOR = 2;
    static final int MAX_BUSY_RETRIES = 1;
    static final long KEY_FRAME_REQUEST_MERGE_US = TimeUnit.MILLISECONDS.toMicros(500);
    static final long KEY_FRAME_RESPONSE_TIMEOUT_US = TimeUnit.SECONDS.toMicros(1);
    static final int KEY_FRAME_RESPONSE_STRIKES = 2;

    public interface DisplaySource {
        DisplaySnapshot snapshot(int displayId);
    }

    public interface Listener {
        void notice(NoticeLevel level, ErrorCode code, String message);

        void sessionStarted(int session, VideoSessionInfo info, String encoder);
    }

    private final EncodingSession.Factory factory;
    private final List<Encoder> encoders;
    private final EncoderLadder.SizeSupport sizeSupport;
    private final DisplaySource displays;
    private final VideoPackets packets;
    private final SessionCounter counter;
    private final Listener listener;
    private final long firstFrameTimeoutNanos;

    private final Object lock = new Object();
    private final AtomicLong keyFrameRequests = new AtomicLong();
    private final EncodeDelayWindow encodeDelays = new EncodeDelayWindow();
    private final Map<String, String> blockModelRefusals = new LinkedHashMap<>();
    private final Map<String, String> keyFrameRefusals = new LinkedHashMap<>();
    private VideoSettings settings;
    private DisplaySnapshot sessionDisplay;
    private EncodingSession current;
    private boolean resetRequested;
    private boolean paused;
    private boolean stopped;

    private EncoderLadder ladder;
    private VideoSettings ladderSettings;
    private final Map<String, Integer> busyRetries = new LinkedHashMap<>();
    private String lastFailure = "";
    private long keyFrameRequestUs;
    private boolean keyFrameRequestPending;
    private int mergedKeyFrameRequests;

    VideoStreamer(EncodingSession.Factory factory, List<Encoder> encoders, EncoderLadder.SizeSupport sizeSupport,
                  DisplaySource displays, VideoPackets.Sink sink, SessionCounter counter, Listener listener,
                  VideoSettings settings, boolean paused, long firstFrameTimeoutNanos) {
        this.factory = factory;
        this.encoders = encoders;
        this.sizeSupport = sizeSupport;
        this.displays = displays;
        this.packets = new VideoPackets(sink);
        this.counter = counter;
        this.listener = listener;
        this.settings = settings;
        this.paused = paused;
        this.firstFrameTimeoutNanos = firstFrameTimeoutNanos;
    }

    public void updateSettings(VideoSettings newSettings) {
        synchronized (lock) {
            settings = newSettings;
            interruptLocked();
        }
    }

    public void displayChanged(DisplaySnapshot snapshot) {
        synchronized (lock) {
            if (snapshot.displayId() == settings.displayId() && !snapshot.sameGeometry(sessionDisplay)) {
                interruptLocked();
            }
        }
    }

    public boolean setBitrate(long bitrate) {
        synchronized (lock) {
            settings = settings.withBitrate(bitrate);
            return current == null || current.setBitrate(settings.bitrate());
        }
    }

    public void requestKeyFrame() {
        synchronized (lock) {
            requestKeyFrameLocked();
        }
    }

    public void restart(String reason) {
        final boolean opened;
        synchronized (lock) {
            opened = !stopped && current != null;
            if (opened) {
                interruptLocked();
            }
        }
        Log.i(opened ? "the computer asks for the encoder to be rebuilt (" + reason
                              + "); the display and the settings stay, the encoder is created again"
                     : "the computer asks for the encoder to be rebuilt (" + reason
                              + "); no encoder is open, so its next first frame is a key frame anyway");
    }

    private void requestKeyFrameLocked() {
        if (current == null) {
            return;
        }
        final long nowUs = MediaClock.nowUs();
        if (keyFrameRequestPending && nowUs - keyFrameRequestUs < KEY_FRAME_REQUEST_MERGE_US) {
            ++mergedKeyFrameRequests;
            return;
        }
        keyFrameRequestPending = true;
        keyFrameRequestUs = nowUs;
        current.requestKeyFrame();
        keyFrameRequests.incrementAndGet();
    }

    private void keyFrameArrived(int session) {
        synchronized (lock) {
            if (!keyFrameRequestPending) {
                return;
            }
            keyFrameRequestPending = false;
            if (mergedKeyFrameRequests > 0) {
                Log.d("video session " + session + ": merged " + mergedKeyFrameRequests + " key frame requests");
                mergedKeyFrameRequests = 0;
            }
        }
    }

    public void setPaused(boolean newPaused) {
        synchronized (lock) {
            paused = newPaused;
            if (current != null) {
                current.setPaused(newPaused);
                if (!newPaused) {
                    keyFrameRequestPending = true;
                    keyFrameRequestUs = MediaClock.nowUs();
                    current.requestKeyFrame();
                    keyFrameRequests.incrementAndGet();
                }
            }
        }
    }

    public void stop() {
        synchronized (lock) {
            stopped = true;
            interruptLocked();
        }
    }

    private boolean stopping() {
        synchronized (lock) {
            return stopped;
        }
    }

    @Override
    public void run() {
        try {
            while (true) {
                final VideoSettings wanted;
                synchronized (lock) {
                    if (stopped) {
                        return;
                    }
                    resetRequested = false;
                    wanted = settings;
                }
                rebuildLadderIfNeeded(wanted);
                final DisplaySnapshot display = displays.snapshot(wanted.displayId());
                if (display == null) {
                    listener.notice(NoticeLevel.ERROR, ErrorCode.NOT_FOUND,
                            "display " + wanted.displayId() + " does not exist");
                    return;
                }
                final PictureCrop crop = PictureCrop.of(wanted);
                final String cropProblem = crop.problemFor(display);
                if (cropProblem != null) {
                    listener.notice(NoticeLevel.ERROR, ErrorCode.INVALID_PARAMETER, cropProblem);
                    return;
                }
                final PictureCrop picture = crop.turned(display.rotation());
                synchronized (lock) {
                    sessionDisplay = display;
                }
                final int pictureWidth = picture.crops() ? picture.width() : display.width();
                final int pictureHeight = picture.crops() ? picture.height() : display.height();
                final EncoderLadder.Attempt attempt = ladder.current(pictureWidth, pictureHeight);
                if (attempt == null) {
                    final String skipped = ladder.skippedSizes();
                    final boolean missing = ladder.namesMissingEncoder();
                    final String why = missing ? "the encoder the video settings name is not on this phone"
                                               : "no video encoder works on this device";
                    listener.notice(NoticeLevel.ERROR, missing ? ErrorCode.NOT_FOUND : ErrorCode.ENCODER_FAILURE,
                            why + (lastFailure.isEmpty() ? "" : "; last failure: " + lastFailure)
                                    + (skipped.isEmpty() ? "" : "; " + skipped));
                    return;
                }
                if (ladder.namesOneEncoder()) {
                    Log.i("the video settings name the encoder " + attempt.encoder() + ", so no other one is tried");
                }
                stream(attempt, display, wanted, picture);
            }
        } catch (IOException e) {
            if (stopping()) {
                Log.d("video stopped: " + e.getMessage());
                return;
            }
            Log.w("video stopped: " + e.getMessage(), e);
            listener.notice(NoticeLevel.WARNING, ErrorCode.CHANNEL_UNAVAILABLE,
                    "the video channel closed: " + e.getMessage());
        }
    }

    private void rebuildLadderIfNeeded(VideoSettings wanted) {
        if (wanted.sameEncoding(ladderSettings)) {
            return;
        }
        ladder = new EncoderLadder(wanted.codec(), encoders, wanted.maxSize(), sizeSupport, wanted.encoder());
        ladderSettings = wanted;
        forgetEncoderFailures();
    }

    private void forgetEncoderFailures() {
        synchronized (lock) {
            blockModelRefusals.clear();
            keyFrameRefusals.clear();
            busyRetries.clear();
        }
    }

    private boolean blockModelAllowed(String key) {
        synchronized (lock) {
            return !blockModelRefusals.containsKey(key);
        }
    }

    private boolean keyFramesAllowed(String key) {
        synchronized (lock) {
            return !keyFrameRefusals.containsKey(key);
        }
    }

    private static String attemptKey(EncoderLadder.Attempt attempt) {
        return attempt.codec().specName() + " " + attempt.encoder() + " " + attempt.size();
    }

    private long firstFrameTimeoutFor(EncoderLadder.Attempt attempt) {
        return attempt.hardware() ? firstFrameTimeoutNanos : firstFrameTimeoutNanos * SOFTWARE_FIRST_FRAME_FACTOR;
    }

    private boolean busyRetriesLeft(String key) {
        synchronized (lock) {
            final Integer used = busyRetries.get(key);
            return used == null || used < MAX_BUSY_RETRIES;
        }
    }

    private void noteBusyRetry(String key) {
        synchronized (lock) {
            busyRetries.merge(key, 1, Integer::sum);
        }
    }

    private void stream(EncoderLadder.Attempt attempt, DisplaySnapshot display, VideoSettings wanted,
                        PictureCrop picture)
            throws IOException {
        final String key = attemptKey(attempt);
        final boolean blockModelAllowed = blockModelAllowed(key);
        final boolean keyFramesOnRequest = keyFramesAllowed(key);
        final EncodingSession session;
        try {
            session = factory.open(attempt, display, wanted, picture, keyFramesOnRequest, blockModelAllowed);
        } catch (EncoderException e) {
            fallBack(attempt, display, picture, e.describe());
            return;
        }
        reportBlockModelFallback(session, attempt, key);
        final boolean startPaused;
        try {
            synchronized (lock) {
                if (stopped) {
                    return;
                }
                current = session;
                keyFrameRequestPending = false;
                mergedKeyFrameRequests = 0;
                if (resetRequested) {
                    session.interrupt();
                }
                startPaused = paused;
                if (startPaused) {
                    session.setPaused(true);
                }
            }
            final int number = counter.next();
            final VideoSessionInfo info = describe(attempt, display, picture);
            packets.session(number, info);
            listener.sessionStarted(number, info, attempt.encoder());
            final long timeoutNanos = firstFrameTimeoutFor(attempt);
            final long deadline = display.isOn() && !startPaused ? System.nanoTime() + timeoutNanos
                    : EncodingSession.NO_DEADLINE;
            if (Log.enabled(Log.Level.DEBUG)) {
                Log.d("session " + number + ": " + attempt + (deadline == EncodingSession.NO_DEADLINE
                        ? ", no first-frame deadline (display state " + display.state() + ", paused " + startPaused + ")"
                        : ", first frame due within " + TimeUnit.NANOSECONDS.toMillis(timeoutNanos) + " ms"));
            }
            drain(session, attempt, display, picture, number, deadline, timeoutNanos, key);
        } finally {
            synchronized (lock) {
                current = null;
            }
            session.close();
        }
    }

    private void drain(EncodingSession session, EncoderLadder.Attempt attempt, DisplaySnapshot display,
                       PictureCrop picture, int number, long firstFrameDeadline, long frameTimeoutNanos, String key)
            throws IOException {
        final boolean judgeKeyFrameRequests = keyFramesAllowed(key);
        boolean formatReported = false;
        long handledRequests = keyFrameRequests.get();
        long keyFrameWaitStartUs = 0;
        int unresponsiveStrikes = 0;
        boolean awaitingKeyFrame = false;
        boolean frameSeen = false;
        while (true) {
            final EncodingSession.Output output;
            try {
                output = session.next(frameSeen ? EncodingSession.NO_DEADLINE : firstFrameDeadline);
            } catch (BlockModelException e) {
                reportBlockModelStopped(session, attempt, key, e);
                return;
            } catch (EncoderException e) {
                if (e.kind() == EncoderException.Kind.BUSY && busyRetriesLeft(key)) {
                    noteBusyRetry(key);
                    listener.notice(NoticeLevel.WARNING, ErrorCode.ENCODER_FAILURE,
                            attempt + " is busy (" + e.describe() + "); trying it once more");
                } else {
                    fallBack(attempt, display, picture, e.describe());
                }
                return;
            }
            if (output == null) {
                fallBack(attempt, display, picture, "no frame within "
                        + TimeUnit.NANOSECONDS.toMillis(frameTimeoutNanos) + " ms");
                return;
            }
            try {
                switch (output.kind) {
                    case END -> {
                        reportSkippedFrames(session, attempt, number);
                        return;
                    }
                    case CONFIG -> packets.config(number, output.data);
                    case FRAME -> {
                        final int flags;
                        final long delayUs;
                        if (output.repeated) {
                            flags = Media.FLAG_REPEATED | Media.FLAG_DISCARDABLE;
                            delayUs = 0;
                        } else {
                            frameSeen = true;
                            flags = (output.keyFrame ? Media.FLAG_KEY_FRAME : 0)
                                    | (NalUnits.discardable(attempt.codec(), output.data) ? Media.FLAG_DISCARDABLE : 0);
                            delayUs = MediaClock.encodeDelayUs(output.ptsUs, output.readyUs);
                        }
                        packets.frame(number, flags, output.ptsUs, delayUs,
                                output.repeated ? null : output.data);
                        if (!output.repeated) {
                            final String delays = encodeDelays.add(output.readyUs, delayUs);
                            if (delays != null) {
                                Log.i("video session " + number + ": " + delays);
                            }
                        }

                        if (!output.repeated) {
                            final long requests = keyFrameRequests.get();
                            if (requests != handledRequests) {
                                handledRequests = requests;
                                if (!awaitingKeyFrame) {
                                    awaitingKeyFrame = true;
                                    keyFrameWaitStartUs = output.readyUs;
                                }
                            }
                            if (output.keyFrame) {
                                awaitingKeyFrame = false;
                                unresponsiveStrikes = 0;
                                keyFrameArrived(number);
                            } else if (awaitingKeyFrame && judgeKeyFrameRequests
                                    && output.readyUs - keyFrameWaitStartUs >= KEY_FRAME_RESPONSE_TIMEOUT_US) {
                                keyFrameWaitStartUs = output.readyUs;
                                if (++unresponsiveStrikes >= KEY_FRAME_RESPONSE_STRIKES) {
                                    ignoreKeyFrameRequest(attempt, key);
                                    return;
                                }
                            }
                        }
                    }
                }
                if (!formatReported) {
                    formatReported = true;
                    Log.i("video session " + number + ": the encoder reports " + session.outputFormatSummary());
                }
            } finally {
                session.release(output);
            }
        }
    }

    private void reportBlockModelFallback(EncodingSession session, EncoderLadder.Attempt attempt, String key) {
        final String problem = session.fallbackReason();
        if (problem == null) {
            return;
        }
        final boolean first;
        synchronized (lock) {
            first = blockModelRefusals.put(key, problem) == null;
        }
        Log.i(problem + "; frames go through the input surface");
        if (!first) {
            return;
        }
        listener.notice(NoticeLevel.WARNING, ErrorCode.ENCODER_FAILURE,
                problem + "; frames go through the input surface until the video settings change");
    }

    private void reportBlockModelStopped(EncodingSession session, EncoderLadder.Attempt attempt, String key,
                                         BlockModelException e) {
        final String problem = attempt.encoder() + " stopped producing frames through the block model ("
                + e.describe() + ") after " + session.skippedFrames() + " skipped source frames";
        synchronized (lock) {
            blockModelRefusals.put(key, problem);
        }
        Log.i(problem + "; using the input surface");
        listener.notice(NoticeLevel.WARNING, ErrorCode.ENCODER_FAILURE, problem + "; using the input surface");
    }

    private void reportSkippedFrames(EncodingSession session, EncoderLadder.Attempt attempt, int number) {
        final long skipped = session.skippedFrames();
        if (skipped <= 0) {
            return;
        }
        final String message = "video session " + number + ": " + attempt.encoder() + " skipped " + skipped
                + " source frames while the encoder caught up";
        Log.i(message);
        listener.notice(NoticeLevel.INFO, ErrorCode.ENCODER_FAILURE, message);
    }

    private void ignoreKeyFrameRequest(EncoderLadder.Attempt attempt, String key) {
        final String problem = attempt.encoder() + " did not answer " + KEY_FRAME_RESPONSE_STRIKES
                + " key-frame requests within " + TimeUnit.MICROSECONDS.toMillis(KEY_FRAME_RESPONSE_TIMEOUT_US)
                + " ms";
        synchronized (lock) {
            keyFrameRefusals.put(key, problem);
        }
        Log.i(problem + "; asking for a key frame every 10 s until the video settings change");
        listener.notice(NoticeLevel.WARNING, ErrorCode.ENCODER_FAILURE,
                problem + "; the picture gets a key frame every 10 s until the video settings change");
        synchronized (lock) {
            interruptLocked();
        }
    }

    private void fallBack(EncoderLadder.Attempt failed, DisplaySnapshot display, PictureCrop picture, String reason) {
        lastFailure = failed + ": " + reason;
        ladder.failed();
        final int pictureWidth = picture.crops() ? picture.width() : display.width();
        final int pictureHeight = picture.crops() ? picture.height() : display.height();
        final EncoderLadder.Attempt next = ladder.current(pictureWidth, pictureHeight);
        if (next != null) {
            listener.notice(NoticeLevel.WARNING, ErrorCode.ENCODER_FAILURE,
                    failed + " failed (" + reason + "); trying " + next);
        }
    }

    private void interruptLocked() {
        resetRequested = true;
        if (current != null) {
            current.interrupt();
        }
    }

    private static VideoSessionInfo describe(EncoderLadder.Attempt attempt, DisplaySnapshot display,
                                             PictureCrop picture) {
        final VideoSessionInfo info = new VideoSessionInfo();
        info.codec = attempt.codec();
        info.frameWidth = attempt.size().width();
        info.frameHeight = attempt.size().height();
        info.displayId = display.displayId() & 0xFFFFFFFFL;
        info.displayWidth = display.width();
        info.displayHeight = display.height();
        info.rotation = display.rotation() & 3;
        info.cropX = picture.x();
        info.cropY = picture.y();
        info.cropWidth = picture.width();
        info.cropHeight = picture.height();
        return info;
    }
}