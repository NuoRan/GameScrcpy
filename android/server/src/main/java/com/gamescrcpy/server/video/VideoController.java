package com.gamescrcpy.server.video;

import android.os.Build;
import android.os.Looper;
import com.gamescrcpy.protocol.Constants;
import com.gamescrcpy.protocol.Enums.ErrorCode;
import com.gamescrcpy.protocol.Enums.NoticeLevel;
import com.gamescrcpy.protocol.Enums.NoticeTopic;
import com.gamescrcpy.protocol.Enums.VideoPriority;
import com.gamescrcpy.protocol.Enums.VideoSource;
import com.gamescrcpy.protocol.Messages.ConfigureVideo;
import com.gamescrcpy.protocol.Messages.Notice;
import com.gamescrcpy.protocol.Messages.ReceiverReport;
import com.gamescrcpy.protocol.Messages.VideoSessionInfo;
import com.gamescrcpy.protocol.Utf8;
import com.gamescrcpy.server.Log;
import com.gamescrcpy.server.MediaClock;
import com.gamescrcpy.server.ThreadPriority;
import com.gamescrcpy.server.device.DisplaySnapshot;
import com.gamescrcpy.server.device.EncoderCatalog.Encoder;
import com.gamescrcpy.server.session.ControlWriter;
import com.gamescrcpy.server.transport.FrameEndpoint;
import com.gamescrcpy.server.transport.MediaEndpoint;
import com.gamescrcpy.server.wrappers.PlatformException;
import java.io.IOException;
import java.util.List;
import java.util.function.IntSupplier;
import java.util.function.LongSupplier;
import java.util.function.Supplier;

public final class VideoController {

    public static final int NO_DISPLAY = -1;
    static final int FIRST_SDK_WITH_INPUT_ON_OTHER_DISPLAYS = 29;

    private static final long STOP_WAIT_MILLIS = 2_000;
    private static final int SEND_BUFFER_BYTES = 64 * 1024;
    private static final long DEFAULT_FRAME_US = 16_667;
    private static final long WINDOW_DIVISOR = 32;
    private static final long MIN_WINDOW_BYTES = 16 * 1024;
    private static final int INDEPENDENT_ALIGNMENT = 8;
    private static final String BROKEN_RESIZE = "cannot resize the independent display";

    private final EncodingSession.Factory factory;
    private final Supplier<List<Encoder>> encoders;
    private final EncoderLadder.SizeSupport sizeSupport;
    private final VideoStreamer.DisplaySource displays;
    private final IndependentDisplays independent;
    private final Runnable threadSetup;
    private final long firstFrameTimeoutNanos;
    private final LongSupplier clock;
    private final IntSupplier sdkInt;
    private final SessionCounter counter = new SessionCounter();
    private final Object lifecycle = new Object();
    private final LinkFallback fallback = new LinkFallback();

    public record Current(int number, VideoSessionInfo info) {
    }

    private record Independent(int displayId, int requestedWidth, int requestedHeight, int requestedDensity,
                               int fullWidth, int fullHeight, int fullDensity, int width, int height,
                               int densityDpi) {
        boolean matches(ConfigureVideo message) {
            return requestedWidth == message.virtualWidth && requestedHeight == message.virtualHeight
                    && requestedDensity == message.virtualDensity;
        }

        Independent sized(int newWidth, int newHeight, int newDensity) {
            return new Independent(displayId, requestedWidth, requestedHeight, requestedDensity, fullWidth,
                    fullHeight, fullDensity, newWidth, newHeight, newDensity);
        }

        Independent resized(int newWidth, int newHeight, int newFittedWidth, int newFittedHeight) {
            return new Independent(displayId, newWidth, newHeight, requestedDensity, newFittedWidth,
                    newFittedHeight, fullDensity, newFittedWidth, newFittedHeight, densityDpi);
        }
    }

    record IndependentSize(int width, int height, int densityDpi) {
    }

    static IndependentSize independentSize(int fullWidth, int fullHeight, int fullDensity, int maxSize) {
        final VideoSize fitted = VideoSize.fit(fullWidth, fullHeight, maxSize, INDEPENDENT_ALIGNMENT);
        final int fullLong = Math.max(fullWidth, fullHeight);
        final int density = fitted.longSide() == fullLong || fullLong <= 0 ? fullDensity
                : Math.max(1, Math.round((float) fullDensity * fitted.longSide() / fullLong));
        return new IndependentSize(fitted.width(), fitted.height(), density);
    }

    private Independent shown;
    private VideoSettings settings;
    private VideoPriority priority = VideoPriority.BALANCED;
    private RateController rate;
    private boolean paused;
    private MediaEndpoint channel;
    private VideoSendQueue queue;
    private VideoStreamer streamer;
    private Thread thread;
    private volatile ControlWriter writer;
    private volatile Current current;
    private boolean bitrateRefused;
    private int encodedLongSide;
    private long receivedBytes;

    public VideoController(EncodingSession.Factory factory, Supplier<List<Encoder>> encoders,
                           EncoderLadder.SizeSupport sizeSupport, VideoStreamer.DisplaySource displays,
                           IndependentDisplays independent) {
        this(factory, encoders, sizeSupport, displays, independent, VideoController::prepareLooper,
                VideoStreamer.FIRST_FRAME_TIMEOUT_NANOS, MediaClock::nowUs, () -> Build.VERSION.SDK_INT);
    }

    VideoController(EncodingSession.Factory factory, Supplier<List<Encoder>> encoders,
                    EncoderLadder.SizeSupport sizeSupport, VideoStreamer.DisplaySource displays, Runnable threadSetup,
                    long firstFrameTimeoutNanos, LongSupplier clock) {
        this(factory, encoders, sizeSupport, displays, null, threadSetup, firstFrameTimeoutNanos, clock,
                () -> FIRST_SDK_WITH_INPUT_ON_OTHER_DISPLAYS);
    }

    VideoController(EncodingSession.Factory factory, Supplier<List<Encoder>> encoders,
                    EncoderLadder.SizeSupport sizeSupport, VideoStreamer.DisplaySource displays,
                    IndependentDisplays independent, Runnable threadSetup, long firstFrameTimeoutNanos,
                    LongSupplier clock) {
        this(factory, encoders, sizeSupport, displays, independent, threadSetup, firstFrameTimeoutNanos, clock,
                () -> FIRST_SDK_WITH_INPUT_ON_OTHER_DISPLAYS);
    }

    VideoController(EncodingSession.Factory factory, Supplier<List<Encoder>> encoders,
                    EncoderLadder.SizeSupport sizeSupport, VideoStreamer.DisplaySource displays,
                    IndependentDisplays independent, Runnable threadSetup, long firstFrameTimeoutNanos,
                    LongSupplier clock, IntSupplier sdkInt) {
        this.factory = factory;
        this.encoders = encoders;
        this.sizeSupport = sizeSupport;
        this.displays = displays;
        this.independent = independent;
        this.threadSetup = threadSetup;
        this.firstFrameTimeoutNanos = firstFrameTimeoutNanos;
        this.clock = clock;
        this.sdkInt = sdkInt;
    }

    public Current current() {
        return current;
    }

    public int sessionNumber() {
        final Current running = current;
        return running == null ? 0 : running.number();
    }

    public void controlConnected(FrameEndpoint newControl) {
        final ControlWriter through = new ControlWriter();
        through.attach(newControl);
        controlConnected(through);
    }

    public void controlConnected(ControlWriter through) {
        writer = through;
        announce();
    }

    private void announce() {
        final boolean reduced;
        synchronized (this) {
            reduced = fallback.level() > 0;
        }
        if (reduced) {
            notice(NoticeLevel.WARNING, ErrorCode.VIDEO_REDUCED, "video still reduced for the link");
        }
    }

    public void videoChannelOpened(MediaEndpoint video) {
        try {
            video.setSendBufferSize(SEND_BUFFER_BYTES);
        } catch (IOException e) {
            Log.w("cannot shrink the video socket's send buffer", e);
        }
        synchronized (lifecycle) {
            final Thread previous;
            final long dropped;
            synchronized (this) {
                dropped = takeDropped();
                previous = detach();
                channel = video;
                receivedBytes = 0;
                if (rate != null) {
                    rate.restart();
                }
            }
            awaitEnd(previous);
            reportDropped(dropped);
            synchronized (this) {
                startIfReady();
            }
        }
    }

    public void configure(ConfigureVideo message) {
        final boolean independentWanted = message.source != VideoSource.DISPLAY;
        if (independentWanted && independent == null) {
            notice(NoticeLevel.ERROR, ErrorCode.CHANNEL_UNAVAILABLE, "this phone cannot run an independent display");
            return;
        }
        if (!independentWanted && !physicalDisplayFits(message)) {
            return;
        }
        boolean restored;
        Independent released = null;
        synchronized (lifecycle) {
            final int displayId;
            if (independentWanted) {
                final Independent previous;
                synchronized (this) {
                    previous = shown;
                }
                if (previous != null && previous.matches(message)) {
                    displayId = previous.displayId();
                } else {
                    final Independent created;
                    try {
                        created = createIndependent(message);
                    } catch (PlatformException e) {
                        notice(NoticeLevel.ERROR, ErrorCode.CHANNEL_UNAVAILABLE,
                                "cannot create the independent display: " + e.getMessage());
                        return;
                    }
                    synchronized (this) {
                        released = shown;
                        shown = created;
                    }
                    displayId = created.displayId();
                }
            } else {
                synchronized (this) {
                    released = shown;
                    shown = null;
                }
                displayId = (int) message.displayId;
            }
            synchronized (this) {
                final VideoSettings requested = VideoSettings.from(message).withDisplayId(displayId)
                        .withPriority(priority);
                final VideoSettings applied = independentWanted ? requested.withoutCrop() : requested;
                if (streamer != null && applied.equals(settings)) {
                    return;
                }
                settings = applied;
                restored = fallback.level() > 0;
                fallback.reset();
                if (rate == null) {
                    rate = new RateController(settings.bitrate());
                    rate.setPriority(priority);
                } else {
                    rate.setCeiling(settings.bitrate());
                }
                fitShown(streamed().maxSize());
                if (streamer != null) {
                    streamer.updateSettings(streamed());
                } else {
                    startIfReady();
                }
            }
        }
        if (released != null) {
            independent.release(released.displayId());
        }
        if (restored) {
            notice(NoticeLevel.INFO, ErrorCode.VIDEO_RESTORED, "video back to the new setting");
        }
    }

    private boolean physicalDisplayFits(ConfigureVideo message) {
        final int displayId = (int) message.displayId;
        final DisplaySnapshot display = displays.snapshot(displayId);
        if (display == null) {
            notice(NoticeLevel.ERROR, ErrorCode.NOT_FOUND, "display " + displayId + " is not on this phone");
            return false;
        }
        final String cropProblem = PictureCrop.of(VideoSettings.from(message).withDisplayId(displayId))
                .problemFor(display);
        if (cropProblem != null) {
            notice(NoticeLevel.ERROR, ErrorCode.INVALID_PARAMETER, cropProblem);
            return false;
        }
        if (displayId != 0 && sdkInt.getAsInt() < FIRST_SDK_WITH_INPUT_ON_OTHER_DISPLAYS) {
            notice(NoticeLevel.ERROR, ErrorCode.UNSUPPORTED_ANDROID, "this phone is below Android 10, so touches and "
                    + "keys cannot go to display " + displayId + "; the main display is the only one that can be "
                    + "controlled");
            return false;
        }
        return true;
    }

    public synchronized int videoDisplay() {
        return settings != null ? settings.displayId() : NO_DISPLAY;
    }

    public synchronized boolean showsIndependent(int displayId) {
        return shown != null && shown.displayId() == displayId;
    }

    public synchronized boolean showsIndependentDisplay() {
        return shown != null;
    }

    public boolean supportsIndependentDisplays() {
        return independent != null;
    }

    public boolean resizeIndependent(int width, int height) {
        final Independent target;
        final VideoSize fitted;
        final int density;
        synchronized (this) {
            if (shown == null || independent == null || settings == null) {
                return false;
            }
            target = shown;
            fitted = VideoSize.fit(width, height, streamed().maxSize(), INDEPENDENT_ALIGNMENT);
            density = target.densityDpi();
        }
        final boolean same = fitted.width() == target.width() && fitted.height() == target.height();
        synchronized (lifecycle) {
            synchronized (this) {
                if (shown == null || shown.displayId() != target.displayId() || shown.width() != target.width()
                        || shown.height() != target.height()) {
                    return false;
                }
            }
            if (!same) {
                try {
                    independent.resize(target.displayId(), fitted.width(), fitted.height(), density);
                } catch (PlatformException e) {
                    Log.w("as the window asks for " + width + "x" + height + ": " + e.getMessage());
                    notice(NoticeLevel.WARNING, ErrorCode.CHANNEL_UNAVAILABLE, BROKEN_RESIZE + ": " + e.getMessage());
                    return false;
                }
            }
            synchronized (this) {
                if (shown == null || shown.displayId() != target.displayId() || shown.width() != target.width()
                        || shown.height() != target.height()) {
                    return false;
                }
                shown = target.resized(width, height, fitted.width(), fitted.height());
            }
            Log.i("independent display " + target.displayId() + (same ? " keeps its " : " is now ")
                    + fitted.width() + "x" + fitted.height() + " at " + density + " dpi as the window asks for "
                    + width + "x" + height);
        }
        return true;
    }

    public void close() {
        connectionLost();
        final Independent released;
        synchronized (lifecycle) {
            synchronized (this) {
                released = shown;
                shown = null;
            }
        }
        if (released != null) {
            independent.release(released.displayId());
        }
    }

    private Independent createIndependent(ConfigureVideo message) throws PlatformException {
        int width = message.virtualWidth;
        int height = message.virtualHeight;
        int densityDpi = message.virtualDensity;
        if (width == 0 || height == 0 || densityDpi == 0) {
            final DisplaySnapshot main = displays.snapshot(0);
            if (main == null) {
                throw new PlatformException("the size of the main display is unknown");
            }
            final boolean turned = (main.rotation() & 1) != 0;
            final int mainWidth = turned ? main.height() : main.width();
            final int mainHeight = turned ? main.width() : main.height();
            if (width == 0 || height == 0) {
                width = mainWidth;
                height = mainHeight;
            }
            if (densityDpi == 0) {
                final int mainLong = Math.max(mainWidth, mainHeight);
                densityDpi = mainLong > 0
                        ? Math.max(1, Math.round((float) main.densityDpi() * Math.max(width, height) / mainLong))
                        : main.densityDpi();
            }
        }
        final IndependentSize size = independentSize(width, height, densityDpi, message.maxSize);
        final int displayId = independent.create(size.width(), size.height(), size.densityDpi());
        final DisplaySnapshot made = displays.snapshot(displayId);
        if (made != null) {
            Log.i("independent display " + displayId + " is " + made.width() + "x" + made.height() + " at "
                    + made.densityDpi() + " dpi, rotation " + made.rotation() + " (asked " + message.virtualWidth + "x"
                    + message.virtualHeight + " at " + message.virtualDensity + " dpi, " + width + "x" + height
                    + " at " + densityDpi + " dpi before the video's long side of at most " + message.maxSize
                    + " px)");
        }
        return new Independent(displayId, message.virtualWidth, message.virtualHeight, message.virtualDensity,
                width, height, densityDpi, size.width(), size.height(), size.densityDpi());
    }

    private void fitShown(int maxSize) {
        if (shown == null || independent == null) {
            return;
        }
        final IndependentSize target = independentSize(shown.fullWidth(), shown.fullHeight(), shown.fullDensity(),
                maxSize);
        final boolean across = (shown.width() > shown.height()) != (shown.fullWidth() > shown.fullHeight());
        final int width = across ? target.height() : target.width();
        final int height = across ? target.width() : target.height();
        resizeShown(width, height, target.densityDpi(), "for a video long side of at most " + maxSize + " px");
    }

    private void resizeShown(int width, int height, int densityDpi, String reason) {
        final Independent target;
        synchronized (this) {
            if (shown == null || independent == null) {
                return;
            }
            if (width == shown.width() && height == shown.height() && densityDpi == shown.densityDpi()) {
                return;
            }
            target = shown;
        }
        try {
            independent.resize(target.displayId(), width, height, densityDpi);
        } catch (PlatformException e) {
            Log.w(reason + ": " + e.getMessage());
            notice(NoticeLevel.WARNING, ErrorCode.CHANNEL_UNAVAILABLE, BROKEN_RESIZE + ": " + e.getMessage());
            return;
        }
        synchronized (this) {
            if (shown != null && shown.displayId() == target.displayId() && shown.width() == target.width()
                    && shown.height() == target.height()) {
                shown = target.sized(width, height, densityDpi);
            }
        }
        Log.i("independent display " + target.displayId() + " resized to " + width + "x" + height + " at "
                + densityDpi + " dpi " + reason);
    }

    private void matchIndependentToPicture(int displayId, int frameWidth, int frameHeight) {
        if (frameWidth <= 0 || frameHeight <= 0) {
            return;
        }
        final Independent current;
        synchronized (this) {
            if (shown == null || shown.displayId() != displayId) {
                return;
            }
            current = shown;
        }
        final boolean across = (frameWidth > frameHeight) != (current.width() > current.height());
        if (!across && frameWidth == current.width() && frameHeight == current.height()) {
            return;
        }
        final int width = across ? frameHeight : frameWidth;
        final int height = across ? frameWidth : frameHeight;
        resizeShown(width, height, current.densityDpi(), "to the picture the encoder makes, "
                + frameWidth + "x" + frameHeight);
    }

    public void setBitrate(long bitrate) {
        final String refused;
        synchronized (this) {
            if (settings == null) {
                return;
            }
            settings = settings.withBitrate(bitrate);
            rate.setCeiling(settings.bitrate());
            refused = streamer == null ? null : setEncoderBitrate(streamer, rate.rate());
        }
        if (refused != null) {
            notice(NoticeLevel.WARNING, ErrorCode.ENCODER_FAILURE, refused);
        }
    }

    private String setEncoderBitrate(VideoStreamer target, long bitrate) {
        if (target.setBitrate(bitrate)) {
            bitrateRefused = false;
            return null;
        }
        if (bitrateRefused) {
            return null;
        }
        bitrateRefused = true;
        return "the encoder did not take the new bit rate of " + bitrate / 1000
                + " kbit/s; the picture keeps the rate it has, and every later change is tried again";
    }

    public synchronized void setMaxFps(int maxFps) {
        if (settings == null) {
            return;
        }
        settings = settings.withMaxFps(maxFps);
        if (streamer != null) {
            streamer.updateSettings(streamed());
        }
    }

    public synchronized void setPriority(VideoPriority newPriority) {
        final boolean encoderChanged = (priority == VideoPriority.QUALITY) != (newPriority == VideoPriority.QUALITY);
        priority = newPriority;
        if (settings != null) {
            settings = settings.withPriority(newPriority);
        }
        if (rate != null) {
            rate.setPriority(newPriority);
        }
        if (queue != null) {
            queue.setFrameLimitUs(VideoSendQueue.limitFor(newPriority));
        }
        if (streamer != null && encoderChanged) {
            streamer.updateSettings(streamed());
        }
    }

    public void receiverReport(ReceiverReport report) {
        final Runnable announcement;
        final MediaEndpoint media;
        final String bitrateRefusal;
        synchronized (this) {
            if (streamer == null || queue == null) {
                return;
            }
            media = channel;
            final long nowUs = clock.getAsLong();
            final long before = rate.rate();
            final long after = rate.report(report, nowUs, queue.waitedUs(), queue.takeAcceptedBytes());
            receivedBytes += report.bytes;
            final boolean congested = rate.lastLoaded() && rate.lastQueueingUs() > RateController.OVERUSE_US;
            queue.setLinkWindow(receivedBytes, congested
                    ? Math.max(MIN_WINDOW_BYTES, rate.receivedAverageBps() / WINDOW_DIVISOR) : Long.MAX_VALUE);
            final int base = baseLongSide();
            final LinkFallback.Change change = fallback.report(
                    LinkFallback.Observation.of(nowUs, rate, settings.bitrate()), LinkFallback.levels(base, settings.maxFps()));
            if (change != LinkFallback.Change.NONE) {
                fitShown(streamed().maxSize());
                streamer.updateSettings(streamed());
                announcement = announcement(change, base);
                bitrateRefusal = null;
            } else {
                announcement = null;
                bitrateRefusal = after != before ? setEncoderBitrate(streamer, after) : null;
            }
            if (after < before) {
                Log.i("video bit rate down to " + after / 1000 + " kbit/s for the link (queueing "
                        + rate.lastQueueingUs() / 1000 + " ms, " + rate.lastReceivedBps() / 1000 + " kbit/s arriving)");
            } else if (after > before && after == settings.bitrate()) {
                Log.i("video bit rate back up to the setting, " + after / 1000 + " kbit/s");
            } else if (after > before) {
                Log.d("video bit rate up to " + after / 1000 + " kbit/s");
            }
        }
        if (media != null) {
            media.feedback(report.lostPackets, report.recoveredPackets);
        }
        if (bitrateRefusal != null) {
            notice(NoticeLevel.WARNING, ErrorCode.ENCODER_FAILURE, bitrateRefusal);
        }
        if (announcement != null) {
            announcement.run();
        }
    }

    public synchronized void requestKeyFrame() {
        if (streamer != null) {
            streamer.requestKeyFrame();
        }
    }

    public synchronized void restartVideo(String reason) {
        if (streamer != null) {
            streamer.restart(reason);
        }
    }

    public synchronized void setPaused(boolean newPaused) {
        paused = newPaused;
        if (streamer != null) {
            streamer.setPaused(newPaused);
        }
    }

    public synchronized void displayChanged(DisplaySnapshot snapshot) {
        if (turnedUpright(snapshot)) {
            return;
        }
        if (streamer != null) {
            streamer.displayChanged(snapshot);
        }
    }

    private boolean turnedUpright(DisplaySnapshot snapshot) {
        if (shown == null || snapshot.displayId() != shown.displayId()) {
            return false;
        }
        if (snapshot.width() == shown.width() && snapshot.height() == shown.height()) {
            return false;
        }
        Log.i("independent display " + shown.displayId() + " turned to rotation " + snapshot.rotation() + " at "
                + snapshot.width() + "x" + snapshot.height() + " at " + shown.densityDpi()
                + " dpi; resizing it so the picture stays upright");
        resizeShown(snapshot.width(), snapshot.height(), shown.densityDpi(), "as the content turned");
        return true;
    }

    public void connectionLost() {
        synchronized (lifecycle) {
            final Thread previous;
            final long dropped;
            synchronized (this) {
                dropped = takeDropped();
                previous = detach();
                channel = null;
                writer = null;
            }
            awaitEnd(previous);
            reportDropped(dropped);
        }
    }

    private void startIfReady() {
        if (settings == null || channel == null || streamer != null) {
            return;
        }
        final long frameUs = settings.maxFps() > 0 ? 1_000_000L / settings.maxFps() : DEFAULT_FRAME_US;
        queue = new VideoSendQueue(channel::writePacket, this::requestKeyFrame, frameUs, clock,
                VideoSendQueue.limitFor(priority));
        final StreamerListener listener = new StreamerListener();
        final VideoStreamer started = new VideoStreamer(factory, encoders.get(), sizeSupport, displays, queue, counter,
                listener, streamed(), paused, firstFrameTimeoutNanos);
        listener.owner = started;
        streamer = started;
        thread = new Thread(() -> {
            ThreadPriority.raise(ThreadPriority.VIDEO);
            threadSetup.run();
            started.run();
            streamerEnded(started);
        }, "gs-video");
        thread.start();
    }

    private Thread detach() {
        if (streamer == null) {
            return null;
        }
        streamer.stop();
        queue.close();
        final Thread stopping = thread;
        streamer = null;
        queue = null;
        thread = null;
        current = null;
        return stopping;
    }

    private long takeDropped() {
        return queue != null ? queue.droppedFrames() : 0;
    }

    private void reportDropped(long dropped) {
        if (dropped > 0) {
            notice(NoticeLevel.INFO, ErrorCode.NONE, "video: " + dropped + " frames were dropped for the link");
        }
    }

    private VideoSettings streamed() {
        final VideoSettings atRate = settings.withBitrate(rate.rate());
        if (fallback.level() == 0) {
            return atRate;
        }
        final int base = baseLongSide();
        return atRate.withMaxSize(fallback.maxSize(base, settings.maxSize()))
                .withMaxFps(fallback.maxFps(base, settings.maxFps()));
    }

    private int baseLongSide() {
        return encodedLongSide > 0 ? encodedLongSide : settings.maxSize();
    }

    private Runnable announcement(LinkFallback.Change change, int base) {
        final int level = fallback.level();
        final int fps = fallback.maxFps(base, settings.maxFps());
        final String limits = "a long side of " + fallback.maxSize(base, settings.maxSize()) + " px"
                + (fps != settings.maxFps() ? " at " + fps + " fps" : "");
        if (change == LinkFallback.Change.DOWN) {
            final String message = "video reduced to " + limits + " for the link (the encoder gave "
                    + fallback.floorAt(level - 1) / 1000 + " kbit/s at " + rate.rate() / 1000 + ")";
            return () -> notice(NoticeLevel.WARNING, ErrorCode.VIDEO_REDUCED, message);
        }
        if (level == 0) {
            return () -> notice(NoticeLevel.INFO, ErrorCode.VIDEO_RESTORED, "video back to the setting as the link widened");
        }
        Log.i("video raised to " + limits + " as the link widened");
        return null;
    }

    private static void awaitEnd(Thread stopping) {
        if (stopping == null) {
            return;
        }
        try {
            stopping.join(STOP_WAIT_MILLIS);
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
        }
        if (stopping.isAlive()) {
            Log.w("the video thread did not release the encoder within " + STOP_WAIT_MILLIS + " ms");
        }
    }

    private void streamerEnded(VideoStreamer ended) {
        final long dropped;
        synchronized (this) {
            if (streamer != ended) {
                return;
            }
            streamer = null;
            queue.close();
            dropped = queue.droppedFrames();
            queue = null;
            thread = null;
            current = null;
            if (channel != null) {
                channel.close();
                channel = null;
            }
        }
        reportDropped(dropped);
    }

    private void notice(NoticeLevel level, ErrorCode code, String message) {
        if (level == NoticeLevel.INFO) {
            Log.i(message);
        } else {
            Log.w(message);
        }
        final Notice notice = noticeOf(level, code, message);
        final ControlWriter through = writer;
        if (through != null) {
            through.write(notice);
        }
    }

    private static Notice noticeOf(NoticeLevel level, ErrorCode code, String message) {
        final Notice notice = new Notice();
        notice.level = level;
        notice.code = code;
        notice.topic = NoticeTopic.VIDEO;
        notice.message = Utf8.fit(message, Constants.MAX_MESSAGE);
        return notice;
    }

    private static void prepareLooper() {
        if (Looper.myLooper() == null) {
            Looper.prepare();
        }
    }

    private final class StreamerListener implements VideoStreamer.Listener {
        private VideoStreamer owner;

        @Override
        public void notice(NoticeLevel level, ErrorCode code, String message) {
            VideoController.this.notice(level, code, message);
        }

        @Override
        public void sessionStarted(int session, VideoSessionInfo info, String encoder) {
            synchronized (VideoController.this) {
                if (streamer != owner) {
                    return;
                }
                current = new Current(session, info);
                bitrateRefused = false;
                if (fallback.level() == 0) {
                    encodedLongSide = Math.max(info.frameWidth, info.frameHeight);
                }
            }
            Log.i("video session " + session + ": " + info.codec.specName() + " " + info.frameWidth + "x"
                    + info.frameHeight + " of display " + info.displayId + " (" + info.displayWidth + "x"
                    + info.displayHeight + ", rotation " + info.rotation + ") with " + encoder);
            matchIndependentToPicture((int) info.displayId, info.frameWidth, info.frameHeight);
        }
    }
}
