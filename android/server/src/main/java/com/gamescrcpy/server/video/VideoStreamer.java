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
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Set;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicLong;

public final class VideoStreamer implements Runnable {

    static final long FIRST_FRAME_TIMEOUT_NANOS = TimeUnit.SECONDS.toNanos(2);
    static final int MAX_STREAM_RETRIES = 2;
    static final long KEY_FRAME_REQUEST_MERGE_US = TimeUnit.MILLISECONDS.toMicros(500);
    static final long KEY_FRAME_RESPONSE_TIMEOUT_US = TimeUnit.SECONDS.toMicros(1);
    static final int KEY_FRAME_RESPONSE_STRIKES = 2;
    static final int MAX_UNRESPONSIVE_ENCODERS = 16;

    private static final Set<String> unresponsiveEncoders = new LinkedHashSet<>();

    static synchronized boolean ignoresKeyFrameRequests(String encoder) {
        return unresponsiveEncoders.contains(encoder);
    }

    static synchronized boolean noteUnresponsive(String encoder) {
        if (unresponsiveEncoders.contains(encoder) || unresponsiveEncoders.size() >= MAX_UNRESPONSIVE_ENCODERS) {
            return false;
        }
        unresponsiveEncoders.add(encoder);
        return true;
    }

    static synchronized void forgetUnresponsiveEncoders() {
        unresponsiveEncoders.clear();
    }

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
    private VideoSettings settings;
    private DisplaySnapshot sessionDisplay;
    private EncodingSession current;
    private boolean resetRequested;
    private boolean paused;
    private boolean stopped;

    private EncoderLadder ladder;
    private VideoSettings ladderSettings;
    private int streamRetries;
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
                if (!wanted.sameLadder(ladderSettings)) {
                    ladder = new EncoderLadder(wanted.codec(), encoders, wanted.maxSize(), sizeSupport);
                    ladderSettings = wanted;
                    streamRetries = 0;
                }
                final DisplaySnapshot display = displays.snapshot(wanted.displayId());
                if (display == null) {
                    listener.notice(NoticeLevel.ERROR, ErrorCode.NOT_FOUND,
                            "display " + wanted.displayId() + " does not exist");
                    return;
                }
                synchronized (lock) {
                    sessionDisplay = display;
                }
                final EncoderLadder.Attempt attempt = ladder.current(display.width(), display.height());
                if (attempt == null) {
                    listener.notice(NoticeLevel.ERROR, ErrorCode.ENCODER_FAILURE,
                            "no video encoder works on this device" + (lastFailure.isEmpty() ? ""
                                    : "; last failure: " + lastFailure));
                    return;
                }
                stream(attempt, display, wanted);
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

    private void stream(EncoderLadder.Attempt attempt, DisplaySnapshot display, VideoSettings wanted)
            throws IOException {
        final EncodingSession session;
        try {
            session = factory.open(attempt, display, wanted, !ignoresKeyFrameRequests(attempt.encoder()));
        } catch (EncoderException e) {
            fallBack(attempt, display, e.describe());
            return;
        }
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
            final VideoSessionInfo info = describe(attempt, display);
            packets.session(number, info);
            listener.sessionStarted(number, info, attempt.encoder());
            final long deadline = display.isOn() && !startPaused ? System.nanoTime() + firstFrameTimeoutNanos
                    : EncodingSession.NO_DEADLINE;
            if (Log.enabled(Log.Level.DEBUG)) {
                Log.d("session " + number + ": " + attempt + (deadline == EncodingSession.NO_DEADLINE
                        ? ", no first-frame deadline (display state " + display.state() + ", paused " + startPaused + ")"
                        : ", first frame due within " + TimeUnit.NANOSECONDS.toMillis(firstFrameTimeoutNanos) + " ms"));
            }
            drain(session, attempt, display, number, deadline);
        } finally {
            synchronized (lock) {
                current = null;
            }
            session.close();
        }
    }

    private void drain(EncodingSession session, EncoderLadder.Attempt attempt, DisplaySnapshot display, int number,
                       long firstFrameDeadline) throws IOException {
        final boolean judgeKeyFrameRequests = !ignoresKeyFrameRequests(attempt.encoder());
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
                Log.i(attempt + ": " + e.describe() + "; using the input surface");
                return;
            } catch (EncoderException e) {
                if (frameSeen && streamRetries < MAX_STREAM_RETRIES) {
                    ++streamRetries;
                    listener.notice(NoticeLevel.WARNING, ErrorCode.ENCODER_FAILURE,
                            attempt + " failed while streaming (" + e.describe() + "); restarting it");
                } else {
                    fallBack(attempt, display, e.describe());
                }
                return;
            }
            if (output == null) {
                fallBack(attempt, display, "no frame within "
                        + TimeUnit.NANOSECONDS.toMillis(firstFrameTimeoutNanos) + " ms");
                return;
            }
            try {
                switch (output.kind) {
                    case END -> {
                        return;
                    }
                    case CONFIG -> packets.config(number, output.data);
                    case FRAME -> {
                        if (!frameSeen) {
                            frameSeen = true;
                            streamRetries = 0;
                        }
                        final int flags = (output.keyFrame ? Media.FLAG_KEY_FRAME : 0)
                                | (NalUnits.discardable(attempt.codec(), output.data) ? Media.FLAG_DISCARDABLE : 0);
                        final long delayUs = MediaClock.encodeDelayUs(output.ptsUs, output.readyUs);
                        packets.frame(number, flags, output.ptsUs, delayUs, output.data);
                        final String delays = encodeDelays.add(output.readyUs, delayUs);
                        if (delays != null) {
                            Log.i("video session " + number + ": " + delays);
                        }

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
                                ignoreKeyFrameRequest(attempt);
                                return;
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

    private void ignoreKeyFrameRequest(EncoderLadder.Attempt attempt) {
        if (noteUnresponsive(attempt.encoder())) {
            Log.i(attempt.encoder() + " does not honour key-frame requests; using a key frame every 10 s");
        }
        synchronized (lock) {
            interruptLocked();
        }
    }

    private void fallBack(EncoderLadder.Attempt failed, DisplaySnapshot display, String reason) {
        lastFailure = failed + ": " + reason;
        streamRetries = 0;
        ladder.failed();
        final EncoderLadder.Attempt next = ladder.current(display.width(), display.height());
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

    private static VideoSessionInfo describe(EncoderLadder.Attempt attempt, DisplaySnapshot display) {
        final VideoSessionInfo info = new VideoSessionInfo();
        info.codec = attempt.codec();
        info.frameWidth = attempt.size().width();
        info.frameHeight = attempt.size().height();
        info.displayId = display.displayId() & 0xFFFFFFFFL;
        info.displayWidth = display.width();
        info.displayHeight = display.height();
        info.rotation = display.rotation() & 3;
        return info;
    }
}
