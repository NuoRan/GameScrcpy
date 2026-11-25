package com.gamescrcpy.server.video;

import com.gamescrcpy.protocol.Enums.VideoCodec;
import com.gamescrcpy.protocol.Enums.VideoPriority;
import com.gamescrcpy.protocol.Messages.ConfigureVideo;

public record VideoSettings(int displayId, VideoCodec codec, int maxSize, int maxFps, long bitrate,
                            int intraRefreshMs, VideoPriority priority, String encoder) {

    public static final long DEFAULT_BITRATE = 8_000_000;

    public VideoSettings(int displayId, VideoCodec codec, int maxSize, int maxFps, long bitrate, int intraRefreshMs) {
        this(displayId, codec, maxSize, maxFps, bitrate, intraRefreshMs, VideoPriority.BALANCED, "");
    }

    public VideoSettings(int displayId, VideoCodec codec, int maxSize, int maxFps, long bitrate, int intraRefreshMs,
                         VideoPriority priority) {
        this(displayId, codec, maxSize, maxFps, bitrate, intraRefreshMs, priority, "");
    }

    public static VideoSettings from(ConfigureVideo message) {
        return new VideoSettings((int) message.displayId, message.codec, message.maxSize, message.maxFps,
                message.bitrate > 0 ? message.bitrate : DEFAULT_BITRATE, message.intraRefreshMs,
                VideoPriority.BALANCED, message.encoder);
    }

    public VideoSettings withBitrate(long newBitrate) {
        return new VideoSettings(displayId, codec, maxSize, maxFps, newBitrate > 0 ? newBitrate : DEFAULT_BITRATE,
                intraRefreshMs, priority, encoder);
    }

    public VideoSettings withMaxFps(int newMaxFps) {
        return new VideoSettings(displayId, codec, maxSize, newMaxFps, bitrate, intraRefreshMs, priority, encoder);
    }

    public VideoSettings withMaxSize(int newMaxSize) {
        return new VideoSettings(displayId, codec, newMaxSize, maxFps, bitrate, intraRefreshMs, priority, encoder);
    }

    public VideoSettings withDisplayId(int newDisplayId) {
        return new VideoSettings(newDisplayId, codec, maxSize, maxFps, bitrate, intraRefreshMs, priority, encoder);
    }

    public VideoSettings withPriority(VideoPriority newPriority) {
        return new VideoSettings(displayId, codec, maxSize, maxFps, bitrate, intraRefreshMs, newPriority, encoder);
    }

    boolean sameEncoding(VideoSettings other) {
        return other != null && codec == other.codec && maxSize == other.maxSize && displayId == other.displayId
                && maxFps == other.maxFps && priority == other.priority && encoder.equals(other.encoder);
    }
}
