package com.gamescrcpy.server.video;

import com.gamescrcpy.protocol.Enums.VideoCodec;
import com.gamescrcpy.protocol.Enums.VideoPriority;
import com.gamescrcpy.protocol.Messages.ConfigureVideo;

public record VideoSettings(int displayId, VideoCodec codec, int maxSize, int maxFps, long bitrate,
                            int intraRefreshMs, VideoPriority priority, String encoder, int cropX, int cropY,
                            int cropWidth, int cropHeight) {

    public static final long DEFAULT_BITRATE = 8_000_000;

    public VideoSettings(int displayId, VideoCodec codec, int maxSize, int maxFps, long bitrate, int intraRefreshMs) {
        this(displayId, codec, maxSize, maxFps, bitrate, intraRefreshMs, VideoPriority.BALANCED, "", 0, 0, 0, 0);
    }

    public VideoSettings(int displayId, VideoCodec codec, int maxSize, int maxFps, long bitrate, int intraRefreshMs,
                         VideoPriority priority) {
        this(displayId, codec, maxSize, maxFps, bitrate, intraRefreshMs, priority, "", 0, 0, 0, 0);
    }

    public static VideoSettings from(ConfigureVideo message) {
        return new VideoSettings((int) message.displayId, message.codec, message.maxSize, message.maxFps,
                message.bitrate > 0 ? message.bitrate : DEFAULT_BITRATE, message.intraRefreshMs,
                VideoPriority.BALANCED, message.encoder, message.cropX, message.cropY, message.cropWidth,
                message.cropHeight);
    }

    public VideoSettings withBitrate(long newBitrate) {
        return new VideoSettings(displayId, codec, maxSize, maxFps, newBitrate > 0 ? newBitrate : DEFAULT_BITRATE,
                intraRefreshMs, priority, encoder, cropX, cropY, cropWidth, cropHeight);
    }

    public VideoSettings withMaxFps(int newMaxFps) {
        return new VideoSettings(displayId, codec, maxSize, newMaxFps, bitrate, intraRefreshMs, priority, encoder,
                cropX, cropY, cropWidth, cropHeight);
    }

    public VideoSettings withMaxSize(int newMaxSize) {
        return new VideoSettings(displayId, codec, newMaxSize, maxFps, bitrate, intraRefreshMs, priority, encoder,
                cropX, cropY, cropWidth, cropHeight);
    }

    public VideoSettings withDisplayId(int newDisplayId) {
        return new VideoSettings(newDisplayId, codec, maxSize, maxFps, bitrate, intraRefreshMs, priority, encoder,
                cropX, cropY, cropWidth, cropHeight);
    }

    public VideoSettings withPriority(VideoPriority newPriority) {
        return new VideoSettings(displayId, codec, maxSize, maxFps, bitrate, intraRefreshMs, newPriority, encoder,
                cropX, cropY, cropWidth, cropHeight);
    }

    public VideoSettings withoutCrop() {
        return cropX == 0 && cropY == 0 && cropWidth == 0 && cropHeight == 0 ? this
                : new VideoSettings(displayId, codec, maxSize, maxFps, bitrate, intraRefreshMs, priority, encoder,
                        0, 0, 0, 0);
    }

    boolean sameEncoding(VideoSettings other) {
        return other != null && codec == other.codec && maxSize == other.maxSize && displayId == other.displayId
                && maxFps == other.maxFps && priority == other.priority && encoder.equals(other.encoder)
                && cropX == other.cropX && cropY == other.cropY && cropWidth == other.cropWidth
                && cropHeight == other.cropHeight;
    }
}
