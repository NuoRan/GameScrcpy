package com.gamescrcpy.server.video;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertNull;
import static org.junit.jupiter.api.Assertions.assertTrue;

import android.media.MediaCodecInfo;
import android.os.Build;
import com.gamescrcpy.protocol.Enums.VideoCodec;
import com.gamescrcpy.protocol.Enums.VideoPriority;
import com.gamescrcpy.server.device.DisplaySnapshot;
import java.util.List;
import org.junit.jupiter.api.Test;

class EncoderFormatTest {

    private static DisplaySnapshot display(long refreshMilliHz) {
        return new DisplaySnapshot(0, 1080, 2400, 0, 0, 0, 420, refreshMilliHz, DisplaySnapshot.STATE_ON, 0, 0, 0,
                0);
    }

    private static VideoSettings settings(int maxFps, int intraRefreshMs) {
        return new VideoSettings(0, VideoCodec.H264, 0, maxFps, VideoSettings.DEFAULT_BITRATE, intraRefreshMs);
    }

    private static MediaCodecSessionFactory.EncoderFormat keys(int maxFps, int intraRefreshMs, int sdkInt,
                                                               boolean keyFramesOnRequest) {
        return MediaCodecSessionFactory.formatKeys(display(120_000), settings(maxFps, intraRefreshMs), sdkInt,
                keyFramesOnRequest);
    }

    private static MediaCodecSessionFactory.EncoderFormat keys(int maxFps, int intraRefreshMs, int sdkInt,
                                                               boolean keyFramesOnRequest, Integer avcHighLevel) {
        final VideoSettings settings = settings(maxFps, intraRefreshMs);
        return MediaCodecSessionFactory.formatKeys(display(120_000), settings, sdkInt, keyFramesOnRequest,
                settings.codec(), avcHighLevel);
    }

    @Test
    void adr0114ThePipelineLatencyIsRequestedOnEveryVersionTheServerRunsOn() {
        assertEquals(1, keys(0, 0, Build.VERSION_CODES.O, true).latency);
        assertEquals(1, keys(0, 0, Build.VERSION_CODES.P, true).latency);
        assertEquals(1, keys(0, 0, Build.VERSION_CODES.TIRAMISU, true).latency);
    }

    @Test
    void adr0114KeyFramesComeEveryHourUnlessTheEncoderIgnoresRequests() {
        assertEquals(3600, keys(0, 0, 35, true).keyFrameIntervalSeconds);
        assertEquals(10, keys(0, 0, 35, false).keyFrameIntervalSeconds);
    }

    @Test
    void adr0114TheEncoderIsToldTheFrameRateAndRepeatsIdleFrames() {
        assertEquals(120, keys(0, 0, 35, true).frameRate);
        assertEquals(60, keys(60, 0, 35, true).frameRate);
        assertEquals(100_000, keys(0, 0, 35, true).repeatAfterUs);
        assertEquals(0, keys(0, 0, 35, true).priority);
    }

    @Test
    void adr0114OptionalKeysAreOnlySetWhenTheyAreAskedFor() {
        final MediaCodecSessionFactory.EncoderFormat plain = keys(0, 0, 35, true);
        assertNull(plain.maxFpsToEncoder);
        assertNull(plain.intraRefreshPeriod);
        assertEquals(0, plain.maxBFrames.intValue());

        final MediaCodecSessionFactory.EncoderFormat limited = keys(60, 2000, 35, true);
        assertEquals(60f, limited.maxFpsToEncoder.floatValue(), 0f);
        assertEquals(120, limited.intraRefreshPeriod.intValue());

        assertNull(keys(0, 0, Build.VERSION_CODES.P, true).maxBFrames);
    }

    @Test
    void r10H264AsksForHighProfileOnlyWhenTheEncoderListsALevel() {
        final MediaCodecSessionFactory.EncoderFormat high = keys(0, 0, 35, true, 0x2000);
        assertEquals(MediaCodecInfo.CodecProfileLevel.AVCProfileHigh, high.profile.intValue());
        assertEquals(0x2000, high.level.intValue());

        final MediaCodecSessionFactory.EncoderFormat plain = keys(0, 0, 35, true, null);
        assertNull(plain.profile);
        assertNull(plain.level);

        final VideoSettings hevcSettings = new VideoSettings(0, VideoCodec.H265, 0, 0, VideoSettings.DEFAULT_BITRATE, 0);
        final MediaCodecSessionFactory.EncoderFormat hevc = MediaCodecSessionFactory.formatKeys(display(120_000),
                hevcSettings, 35, true, VideoCodec.H265, 0x2000);
        assertNull(hevc.profile);
        assertNull(hevc.level);
    }

    @Test
    void r10ARejectedHighProfileKeepsTheLowLatencyFallbackAndEndsWithoutAProfile() {
        assertEquals(List.of(
                new MediaCodecSessionFactory.EncoderSetup(true, true, true),
                new MediaCodecSessionFactory.EncoderSetup(true, true, false),
                new MediaCodecSessionFactory.EncoderSetup(false, false, false)),
                MediaCodecSessionFactory.encoderSetups(true, true, true));
        assertEquals(List.of(
                new MediaCodecSessionFactory.EncoderSetup(true, true, false),
                new MediaCodecSessionFactory.EncoderSetup(false, false, false)),
                MediaCodecSessionFactory.encoderSetups(true, false, true));
        assertEquals(List.of(
                new MediaCodecSessionFactory.EncoderSetup(false, false, true),
                new MediaCodecSessionFactory.EncoderSetup(false, false, false)),
                MediaCodecSessionFactory.encoderSetups(false, true, true));
        assertEquals(List.of(new MediaCodecSessionFactory.EncoderSetup(false, false, false)),
                MediaCodecSessionFactory.encoderSetups(false, false, true));
    }

    @Test
    void r10QualcommKeepsTheOperatingRateButNotTheLowLatencyKeyForPictureQuality() {
        assertTrue(MediaCodecSessionFactory.lowLatencyKeyWanted(VideoPriority.BALANCED));
        assertFalse(MediaCodecSessionFactory.lowLatencyKeyWanted(VideoPriority.QUALITY));
        assertTrue(MediaCodecSessionFactory.lowLatencyKeyWanted(VideoPriority.LATENCY));
        assertEquals(List.of(
                new MediaCodecSessionFactory.EncoderSetup(true, false, true),
                new MediaCodecSessionFactory.EncoderSetup(true, false, false),
                new MediaCodecSessionFactory.EncoderSetup(false, false, false)),
                MediaCodecSessionFactory.encoderSetups(true, true, false));
        assertEquals(List.of(
                new MediaCodecSessionFactory.EncoderSetup(true, false, false),
                new MediaCodecSessionFactory.EncoderSetup(false, false, false)),
                MediaCodecSessionFactory.encoderSetups(true, false, false));
        assertEquals(List.of(
                new MediaCodecSessionFactory.EncoderSetup(false, false, true),
                new MediaCodecSessionFactory.EncoderSetup(false, false, false)),
                MediaCodecSessionFactory.encoderSetups(false, true, false));
    }

    @Test
    void r10TheReportedProfileIsNamed() {
        assertEquals("High",
                MediaCodecSessionFactory.profileName("video/avc", MediaCodecInfo.CodecProfileLevel.AVCProfileHigh));
        assertEquals("8", MediaCodecSessionFactory.profileName("video/hevc", 8));
    }
}
