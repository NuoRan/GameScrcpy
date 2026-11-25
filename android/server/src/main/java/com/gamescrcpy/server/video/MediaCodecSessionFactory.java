package com.gamescrcpy.server.video;

import android.annotation.SuppressLint;
import android.graphics.ImageFormat;
import android.graphics.Rect;
import android.hardware.HardwareBuffer;
import android.media.ImageReader;
import android.media.MediaCodec;
import android.media.MediaCodecInfo;
import android.media.MediaFormat;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.HandlerThread;
import android.view.Surface;
import com.gamescrcpy.protocol.Enums.VideoCodec;
import com.gamescrcpy.protocol.Enums.VideoPriority;
import com.gamescrcpy.server.Log;
import com.gamescrcpy.server.MediaClock;
import com.gamescrcpy.server.Options;
import com.gamescrcpy.server.ThreadPriority;
import com.gamescrcpy.server.device.DisplaySnapshot;
import com.gamescrcpy.server.device.EncoderCatalog;
import com.gamescrcpy.server.wrappers.DisplayMirror;
import com.gamescrcpy.server.wrappers.PlatformException;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

public final class MediaCodecSessionFactory implements EncodingSession.Factory {

    static final int KEY_FRAME_INTERVAL_SECONDS = 3600;
    static final int FALLBACK_KEY_FRAME_INTERVAL_SECONDS = 10;
    static final int BLOCK_MODEL_MAX_IN_FLIGHT = 4;
    static final int BLOCK_MODEL_SPARE_IMAGES = 7;
    static final int BLOCK_MODEL_IMAGE_COUNT = BLOCK_MODEL_MAX_IN_FLIGHT + BLOCK_MODEL_SPARE_IMAGES;
    static final int INPUT_SURFACE_FPS_LIMIT = 100;
    private static final long REPEAT_FRAME_AFTER_US = 100_000;
    private static final String KEY_MAX_FPS_TO_ENCODER = "max-fps-to-encoder";
    static final String KEY_QTI_LOW_LATENCY = "vendor.qti-ext-enc-low-latency.enable";
    private static final int NOMINAL_FPS = 60;
    static final int UNKNOWN_FPS = 0;
    private static final int MAX_FPS = 240;
    private static final int PRIORITY = 0;
    private static final long BLOCK_MODEL_USAGE = HardwareBuffer.USAGE_VIDEO_ENCODE;

    static final class EncoderFormat {
        final int frameRate;
        final int keyFrameIntervalSeconds;
        final long repeatAfterUs;
        final int priority;
        final Integer maxBFrames;
        final int latency;
        final Float maxFpsToEncoder;
        final Integer intraRefreshPeriod;
        final Integer profile;
        final Integer level;

        EncoderFormat(int frameRate, int keyFrameIntervalSeconds, long repeatAfterUs, int priority, Integer maxBFrames,
                      int latency, Float maxFpsToEncoder, Integer intraRefreshPeriod, Integer profile, Integer level) {
            this.frameRate = frameRate;
            this.keyFrameIntervalSeconds = keyFrameIntervalSeconds;
            this.repeatAfterUs = repeatAfterUs;
            this.priority = priority;
            this.maxBFrames = maxBFrames;
            this.latency = latency;
            this.maxFpsToEncoder = maxFpsToEncoder;
            this.intraRefreshPeriod = intraRefreshPeriod;
            this.profile = profile;
            this.level = level;
        }
    }

    static boolean lowLatencyKeyWanted(VideoPriority priority) {
        return priority != VideoPriority.QUALITY;
    }

    private final NewDisplays independent;
    private final int blockInput;

    public MediaCodecSessionFactory(NewDisplays independent, int blockInput) {
        this.independent = independent;
        this.blockInput = blockInput;
    }

    static boolean blockModelWanted(int choice, int sdkInt, int peakFps) {
        if (choice == Options.BLOCK_INPUT_OFF || sdkInt < Build.VERSION_CODES.R) {
            return false;
        }
        return choice == Options.BLOCK_INPUT_ON || peakFps > INPUT_SURFACE_FPS_LIMIT;
    }

    static int peakFrameRate(DisplaySnapshot display, VideoSettings settings) {
        if (settings.maxFps() > 0) {
            return settings.maxFps();
        }
        return frameRateOf(display.refreshMilliHz(), display.peakRefreshMilliHz());
    }

    static int frameRateOf(long refreshMilliHz, long peakRefreshMilliHz) {
        final long peak = Math.max(refreshMilliHz, peakRefreshMilliHz);
        if (peak <= 0) {
            return UNKNOWN_FPS;
        }
        return (int) Math.min(Math.round(peak / 1000.0), MAX_FPS);
    }

    static int frameRate(DisplaySnapshot display, VideoSettings settings) {
        if (settings.maxFps() > 0) {
            return settings.maxFps();
        }
        return frameRateOf(display.refreshMilliHz(), display.peakRefreshMilliHz());
    }

    @Override
    public EncodingSession open(EncoderLadder.Attempt attempt, DisplaySnapshot display, VideoSettings settings,
                                PictureCrop picture, boolean keyFramesOnRequest, boolean blockModelAllowed)
            throws EncoderException {
        final int intervalSeconds = keyFrameIntervalSeconds(keyFramesOnRequest);
        final String blockModelProblem;
        final int peak = peakFrameRate(display, settings);
        if (blockModelAllowed && peak == UNKNOWN_FPS && blockInput != Options.BLOCK_INPUT_ON) {
            Log.w(attempt.encoder() + ": the block model stays off because this phone does not say how fast its "
                    + "display refreshes");
        }
        if (blockModelAllowed && blockModelWanted(blockInput, Build.VERSION.SDK_INT, peak)) {
            final BlockAttempt block = openBlockModel(attempt, display, settings, picture, keyFramesOnRequest,
                    intervalSeconds);
            if (block.session() != null) {
                return block.session();
            }
            blockModelProblem = block.problem();
        } else {
            blockModelProblem = null;
        }
        MediaCodec codec;
        try {
            codec = MediaCodec.createByCodecName(attempt.encoder());
        } catch (IOException | RuntimeException e) {
            throw encoderFailure(attempt, "create", e);
        }
        Surface surface = null;
        Runnable projection = null;
        try {
            configure(codec, attempt, display, settings, keyFramesOnRequest, supportedVendorParameters(codec));
            surface = codec.createInputSurface();
            projection = project(display, picture, attempt, surface);
            codec.start();
            return new Session(codec, surface, projection, intervalSeconds, blockModelProblem);
        } catch (EncoderException e) {
            release(projection, surface, codec);
            throw e;
        } catch (RuntimeException | PlatformException e) {
            release(projection, surface, codec);
            throw encoderFailure(attempt, "start", e);
        }
    }

    private static void release(Runnable projection, Surface surface, MediaCodec codec) {
        if (projection != null) {
            projection.run();
        }
        codec.release();
        if (surface != null) {
            surface.release();
        }
    }

    private record BlockAttempt(EncodingSession session, String problem) {
    }

    private BlockAttempt openBlockModel(EncoderLadder.Attempt attempt, DisplaySnapshot display,
                                        VideoSettings settings, PictureCrop picture, boolean keyFramesOnRequest,
                                        int intervalSeconds) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R) {
            return new BlockAttempt(null, null);
        }
        MediaCodec codec = null;
        ImageReader reader = null;
        HandlerThread inputThread = null;
        HandlerThread codecThread = null;
        BlockModelSession session = null;
        Runnable projection = null;
        try {
            codec = MediaCodec.createByCodecName(attempt.encoder());
            final List<String> vendorParameters = supportedVendorParameters(codec);
            inputThread = new HandlerThread("gs-block-input");
            inputThread.start();
            final Handler inputHandler = new Handler(inputThread.getLooper());
            inputHandler.post(() -> ThreadPriority.raise(ThreadPriority.VIDEO));
            codecThread = new HandlerThread("gs-block-codec");
            codecThread.start();
            final Handler codecHandler = new Handler(codecThread.getLooper());
            codecHandler.post(() -> ThreadPriority.raise(ThreadPriority.VIDEO));
            reader = ImageReader.newInstance(attempt.size().width(), attempt.size().height(), ImageFormat.PRIVATE,
                    BLOCK_MODEL_IMAGE_COUNT, BLOCK_MODEL_USAGE);
            session = new BlockModelSession(attempt.encoder(), codec, reader, inputThread, inputHandler, codecThread,
                    intervalSeconds, settings.maxFps(), BLOCK_MODEL_MAX_IN_FLIGHT);
            configureBlockModel(codec, attempt, display, settings, keyFramesOnRequest, vendorParameters,
                    session.callback(), codecHandler);
            session.start();
            projection = project(display, picture, attempt, reader.getSurface());
            session.attach(projection);
            Log.i(attempt.encoder() + " hands frames to the encoder through the block model");
            return new BlockAttempt(session, null);
        } catch (IOException | RuntimeException | PlatformException | EncoderException e) {
            String problem = attempt.encoder() + " cannot use the block model (" + describe(e) + ")";
            Log.i(problem + "; using the input surface");
            if (projection != null) {
                projection.run();
            }
            if (session != null) {
                session.close();
                if (!session.releaseProblem().isEmpty()) {
                    problem = problem + "; it could not be released either (" + session.releaseProblem()
                            + "), so the encoder stays taken until the video session ends";
                    Log.w(problem);
                }
            } else {
                if (inputThread != null) {
                    inputThread.quitSafely();
                }
                if (codecThread != null) {
                    codecThread.quitSafely();
                }
                if (reader != null) {
                    reader.close();
                }
                if (codec != null) {
                    codec.release();
                }
            }
            return new BlockAttempt(null, problem);
        }
    }

    @SuppressLint({"NewApi", "InlinedApi"})
    private static void configureBlockModel(MediaCodec codec, EncoderLadder.Attempt attempt, DisplaySnapshot display,
                                            VideoSettings settings, boolean keyFramesOnRequest,
                                            List<String> vendorParameters, MediaCodec.Callback callback, Handler handler)
            throws EncoderException {
        configure(codec, attempt, display, settings, keyFramesOnRequest, vendorParameters,
                MediaCodec.CONFIGURE_FLAG_ENCODE | MediaCodec.CONFIGURE_FLAG_USE_BLOCK_MODEL, callback, handler);
    }

    private Runnable project(DisplaySnapshot display, PictureCrop picture, EncoderLadder.Attempt attempt,
                             Surface surface) throws PlatformException {
        if (independent != null && independent.owns(display.displayId())) {
            if (attempt.size().width() != display.width() || attempt.size().height() != display.height()) {
                Log.i(attempt.encoder() + " makes " + attempt.size() + " of the " + display.width() + "x"
                        + display.height() + " independent display " + display.displayId()
                        + "; the display follows the size the encoder makes");
            }
            independent.attach(display.displayId(), surface);
            return () -> {
            };
        }
        final DisplayMirror mirror = DisplayMirror.create(display, rectOf(picture), attempt.size().width(),
                attempt.size().height(), surface);
        return mirror::close;
    }

    static int keyFrameIntervalSeconds(boolean keyFramesOnRequest) {
        return keyFramesOnRequest ? KEY_FRAME_INTERVAL_SECONDS : FALLBACK_KEY_FRAME_INTERVAL_SECONDS;
    }

    private static Rect rectOf(PictureCrop picture) {
        return picture.crops() ? new Rect(picture.x(), picture.y(), picture.x() + picture.width(),
                                          picture.y() + picture.height()) : null;
    }

    static String formatSummary(MediaCodec codec, int keyFrameIntervalSeconds) {
        final MediaFormat reported;
        try {
            reported = codec.getOutputFormat();
        } catch (IllegalStateException e) {
            return "no output format";
        }
        final Integer latency = integerOrNull(reported, MediaFormat.KEY_LATENCY);
        final Integer reorder = integerOrNull(reported, MediaFormat.KEY_OUTPUT_REORDER_DEPTH);
        final Integer interval = integerOrNull(reported, MediaFormat.KEY_I_FRAME_INTERVAL);
        final Integer profile = integerOrNull(reported, MediaFormat.KEY_PROFILE);
        final Integer level = integerOrNull(reported, MediaFormat.KEY_LEVEL);
        final String mime = stringOrNull(reported, MediaFormat.KEY_MIME);
        final int seconds = interval == null ? keyFrameIntervalSeconds : interval.intValue();
        return "latency " + (latency != null ? latency.toString() : "not reported")
                + (reorder != null ? ", reorder depth " + reorder : "")
                + ", key frame interval " + seconds + " s"
                + (profile != null ? ", profile " + profileName(mime, profile) : "")
                + (profile != null && level != null ? " level " + level : "");
    }

    static String profileName(String mime, int profile) {
        if (EncoderCatalog.mimeType(VideoCodec.H264).equals(mime)) {
            return switch (profile) {
                case MediaCodecInfo.CodecProfileLevel.AVCProfileBaseline -> "Baseline";
                case MediaCodecInfo.CodecProfileLevel.AVCProfileMain -> "Main";
                case MediaCodecInfo.CodecProfileLevel.AVCProfileHigh -> "High";
                default -> Integer.toString(profile);
            };
        }
        return Integer.toString(profile);
    }

    private static Integer integerOrNull(MediaFormat format, String key) {
        try {
            return format.containsKey(key) ? format.getInteger(key) : null;
        } catch (ClassCastException e) {
            return null;
        }
    }

    private static String stringOrNull(MediaFormat format, String key) {
        try {
            return format.containsKey(key) ? format.getString(key) : null;
        } catch (ClassCastException e) {
            return null;
        }
    }

    @SuppressLint("NewApi")
    static List<String> supportedVendorParameters(MediaCodec codec) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.S) {
            return List.of();
        }
        try {
            final List<String> names = codec.getSupportedVendorParameters();
            return names == null || names.isEmpty() ? List.of() : List.copyOf(names);
        } catch (RuntimeException e) {
            Log.d("cannot list the vendor parameters of the encoder: " + e.getMessage());
            return List.of();
        }
    }

    private static String describe(Throwable error) {
        return error instanceof EncoderException encoder ? encoder.describe() : String.valueOf(error);
    }

    private static void configure(MediaCodec codec, EncoderLadder.Attempt attempt, DisplaySnapshot display,
                                  VideoSettings settings, boolean keyFramesOnRequest, List<String> vendorParameters)
            throws EncoderException {
        configure(codec, attempt, display, settings, keyFramesOnRequest, vendorParameters,
                MediaCodec.CONFIGURE_FLAG_ENCODE, null, null);
    }

    private static void configure(MediaCodec codec, EncoderLadder.Attempt attempt, DisplaySnapshot display,
                                  VideoSettings settings, boolean keyFramesOnRequest, List<String> vendorParameters,
                                  int flags, MediaCodec.Callback callback, Handler handler) throws EncoderException {
        final int sdkInt = Build.VERSION.SDK_INT;
        final Integer highLevel = attempt.codec() == VideoCodec.H264 && sdkInt >= Build.VERSION_CODES.Q
                ? EncoderCatalog.highestLevel(attempt.encoder(), attempt.codec(),
                        MediaCodecInfo.CodecProfileLevel.AVCProfileHigh)
                : null;
        final EncoderFormat keys = formatKeys(display, settings, sdkInt, keyFramesOnRequest, attempt.codec(),
                highLevel);
        if (frameRate(display, settings) == UNKNOWN_FPS) {
            Log.w(attempt.encoder() + ": this phone does not say how fast its display refreshes, so the encoder is "
                    + "told " + keys.frameRate + " frames a second");
        }
        final Map<String, Object> values = encoderKeys(vendorParameters, sdkInt, settings.priority(), keys);
        Log.i(attempt.encoder() + ": vendor parameters " + vendorParameters + (values.containsKey(KEY_QTI_LOW_LATENCY)
                ? "; setting the low-latency key" : "; not setting the low-latency key"));
        final MediaFormat mediaFormat = format(attempt, settings, values);
        try {
            if (callback != null) {
                codec.setCallback(callback, handler);
            }
            codec.configure(mediaFormat, null, null, flags);
        } catch (IllegalArgumentException | IllegalStateException e) {
            Log.w(attempt.encoder() + " rejected the format: " + e.getMessage());
            throw encoderFailure(attempt, "configure", e);
        }
    }

    static EncoderException encoderFailure(EncoderLadder.Attempt attempt, String stage, Throwable cause) {
        return new EncoderException(kindOf(cause), attempt.encoder() + " cannot " + stage + " " + attempt.size(),
                cause);
    }

    static EncoderException.Kind kindOf(Throwable cause) {
        if (cause instanceof MediaCodec.CodecException codec) {
            if (codec.isTransient()) {
                return EncoderException.Kind.BUSY;
            }
            return codec.isRecoverable() ? EncoderException.Kind.FAILURE : EncoderException.Kind.UNSUPPORTED;
        }
        if (cause instanceof IllegalArgumentException || cause instanceof UnsupportedOperationException) {
            return EncoderException.Kind.UNSUPPORTED;
        }
        return EncoderException.Kind.FAILURE;
    }

    @SuppressLint("InlinedApi")
    static Map<String, Object> encoderKeys(List<String> vendorParameters, int sdkInt, VideoPriority priority,
                                           EncoderFormat keys) {
        final Map<String, Object> values = new LinkedHashMap<>();
        values.put(MediaFormat.KEY_FRAME_RATE, keys.frameRate);
        values.put(MediaFormat.KEY_I_FRAME_INTERVAL, keys.keyFrameIntervalSeconds);
        values.put(MediaFormat.KEY_REPEAT_PREVIOUS_FRAME_AFTER, keys.repeatAfterUs);
        values.put(MediaFormat.KEY_PRIORITY, keys.priority);
        if (keys.maxBFrames != null) {
            values.put(MediaFormat.KEY_MAX_B_FRAMES, keys.maxBFrames);
        }
        values.put(MediaFormat.KEY_LATENCY, keys.latency);
        if (keys.maxFpsToEncoder != null) {
            values.put(KEY_MAX_FPS_TO_ENCODER, keys.maxFpsToEncoder);
        }
        if (keys.intraRefreshPeriod != null) {
            values.put(MediaFormat.KEY_INTRA_REFRESH_PERIOD, keys.intraRefreshPeriod);
        }
        if (keys.profile != null) {
            values.put(MediaFormat.KEY_PROFILE, keys.profile);
            values.put(MediaFormat.KEY_LEVEL, keys.level);
        }
        if (lowLatencyKeyWanted(priority) && sdkInt >= Build.VERSION_CODES.S
                && vendorParameters.contains(KEY_QTI_LOW_LATENCY)) {
            values.put(KEY_QTI_LOW_LATENCY, 1);
        }
        return Map.copyOf(values);
    }

    static EncoderFormat formatKeys(DisplaySnapshot display, VideoSettings settings, int sdkInt,
                                    boolean keyFramesOnRequest) {
        return formatKeys(display, settings, sdkInt, keyFramesOnRequest, settings.codec(), null);
    }

    static EncoderFormat formatKeys(DisplaySnapshot display, VideoSettings settings, int sdkInt,
                                    boolean keyFramesOnRequest, VideoCodec codec, Integer avcHighLevel) {
        final int reported = frameRate(display, settings);
        final int fps = reported > 0 ? reported : NOMINAL_FPS;
        final Integer maxBFrames = sdkInt >= Build.VERSION_CODES.Q ? Integer.valueOf(0) : null;
        final Float maxFpsToEncoder = settings.maxFps() > 0 ? Float.valueOf(settings.maxFps()) : null;
        final Integer intraRefreshPeriod = settings.intraRefreshMs() > 0
                ? Integer.valueOf(Math.max(1, (int) Math.ceil(settings.intraRefreshMs() * fps / 1000.0))) : null;
        final boolean high = avcHighLevel != null && avcHighLevel > 0 && codec == VideoCodec.H264;
        return new EncoderFormat(fps, keyFrameIntervalSeconds(keyFramesOnRequest), REPEAT_FRAME_AFTER_US, PRIORITY,
                maxBFrames, 1, maxFpsToEncoder, intraRefreshPeriod,
                high ? Integer.valueOf(MediaCodecInfo.CodecProfileLevel.AVCProfileHigh) : null,
                high ? avcHighLevel : null);
    }

    private static MediaFormat format(EncoderLadder.Attempt attempt, VideoSettings settings,
                                      Map<String, Object> values) {
        final MediaFormat format = MediaFormat.createVideoFormat(EncoderCatalog.mimeType(attempt.codec()),
                attempt.size().width(), attempt.size().height());
        format.setInteger(MediaFormat.KEY_COLOR_FORMAT, MediaCodecInfo.CodecCapabilities.COLOR_FormatSurface);
        format.setInteger(MediaFormat.KEY_COLOR_RANGE, MediaFormat.COLOR_RANGE_LIMITED);
        format.setInteger(MediaFormat.KEY_BIT_RATE, (int) Math.min(settings.bitrate(), Integer.MAX_VALUE));
        for (Map.Entry<String, Object> value : values.entrySet()) {
            setKey(format, value.getKey(), value.getValue());
        }
        return format;
    }

    private static void setKey(MediaFormat format, String name, Object value) {
        if (value instanceof Integer integer) {
            format.setInteger(name, integer.intValue());
        } else if (value instanceof Long number) {
            format.setLong(name, number.longValue());
        } else if (value instanceof Float number) {
            format.setFloat(name, number.floatValue());
        } else {
            throw new IllegalArgumentException("no MediaFormat setter for " + name);
        }
    }

    private static final class Session implements EncodingSession {
        private final MediaCodec codec;
        private final Surface surface;
        private final Runnable projection;
        private final int keyFrameIntervalSeconds;
        private final MediaCodec.BufferInfo info = new MediaCodec.BufferInfo();
        private final Output output = new Output();
        private final ParameterFailures failures = new ParameterFailures();
        private final String blockModelProblem;
        private boolean endPending;

        Session(MediaCodec codec, Surface surface, Runnable projection, int keyFrameIntervalSeconds,
                String blockModelProblem) {
            this.codec = codec;
            this.surface = surface;
            this.projection = projection;
            this.keyFrameIntervalSeconds = keyFrameIntervalSeconds;
            this.blockModelProblem = blockModelProblem;
        }

        @Override
        public String fallbackReason() {
            return blockModelProblem;
        }

        @Override
        public Output next(long deadlineNanos) throws EncoderException {
            if (endPending) {
                return end();
            }
            while (true) {
                final long timeoutUs = deadlineNanos == NO_DEADLINE ? -1
                        : Math.max(0, (deadlineNanos - System.nanoTime()) / 1000);
                final int index;
                try {
                    index = codec.dequeueOutputBuffer(info, timeoutUs);
                } catch (IllegalStateException e) {
                    throw new EncoderException(EncoderException.Kind.FAILURE, "the encoder failed", e);
                }
                if (index == MediaCodec.INFO_TRY_AGAIN_LATER) {
                    if (deadlineNanos == NO_DEADLINE) {
                        continue;
                    }
                    return null;
                }
                if (index < 0) {
                    continue;
                }
                final boolean last = (info.flags & MediaCodec.BUFFER_FLAG_END_OF_STREAM) != 0;
                if (info.size <= 0) {
                    codec.releaseOutputBuffer(index, false);
                    if (last) {
                        return end();
                    }
                    continue;
                }
                final ByteBuffer data = codec.getOutputBuffer(index);
                data.limit(info.offset + info.size);
                data.position(info.offset);
                output.kind = (info.flags & MediaCodec.BUFFER_FLAG_CODEC_CONFIG) != 0 ? Kind.CONFIG : Kind.FRAME;
                output.data = data;
                output.ptsUs = info.presentationTimeUs;
                output.readyUs = MediaClock.nowUs();
                output.keyFrame = (info.flags & MediaCodec.BUFFER_FLAG_KEY_FRAME) != 0;
                output.repeated = false;
                output.index = index;
                endPending = last;
                return output;
            }
        }

        private Output end() {
            output.kind = Kind.END;
            output.data = null;
            output.repeated = false;
            output.index = -1;
            return output;
        }

        @Override
        public void release(Output released) {
            if (released.index >= 0) {
                try {
                    codec.releaseOutputBuffer(released.index, false);
                } catch (IllegalStateException ignored) {
                }
                released.index = -1;
            }
        }

        @Override
        public void interrupt() {
            try {
                codec.signalEndOfInputStream();
            } catch (IllegalStateException ignored) {
            }
        }

        @Override
        public boolean setBitrate(long bitrate) {
            final Bundle parameters = new Bundle();
            parameters.putInt(MediaCodec.PARAMETER_KEY_VIDEO_BITRATE, (int) Math.min(bitrate, Integer.MAX_VALUE));
            return setParameters(ParameterFailures.Parameter.BIT_RATE, parameters);
        }

        @Override
        public boolean requestKeyFrame() {
            final Bundle parameters = new Bundle();
            parameters.putInt(MediaCodec.PARAMETER_KEY_REQUEST_SYNC_FRAME, 0);
            return setParameters(ParameterFailures.Parameter.KEY_FRAME, parameters);
        }

        @Override
        public boolean setPaused(boolean paused) {
            final Bundle parameters = new Bundle();
            parameters.putInt(MediaCodec.PARAMETER_KEY_SUSPEND, paused ? 1 : 0);
            return setParameters(ParameterFailures.Parameter.PAUSE, parameters);
        }

        @Override
        public String outputFormatSummary() {
            return formatSummary(codec, keyFrameIntervalSeconds);
        }

        private boolean setParameters(ParameterFailures.Parameter parameter, Bundle parameters) {
            try {
                codec.setParameters(parameters);
                return true;
            } catch (IllegalStateException e) {
                if (failures.first(parameter)) {
                    Log.w("the encoder did not take " + parameter.description(), e);
                }
                return false;
            }
        }

        @Override
        public void close() {
            projection.run();
            try {
                codec.stop();
            } catch (IllegalStateException ignored) {
            }
            codec.release();
            surface.release();
        }
    }
}
