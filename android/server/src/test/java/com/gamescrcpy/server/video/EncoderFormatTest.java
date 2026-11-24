package com.gamescrcpy.server.video;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertNull;

import android.media.MediaCodecInfo;
import android.media.MediaFormat;
import android.os.Build;
import com.gamescrcpy.protocol.Enums.VideoCodec;
import com.gamescrcpy.protocol.Enums.VideoPriority;
import com.gamescrcpy.server.device.DisplaySnapshot;
import java.util.List;
import java.util.Map;
import org.junit.jupiter.api.Test;

class EncoderFormatTest {

    private static final List<String> NO_VENDOR_PARAMETERS = List.of();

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

    private static Map<String, Object> encoderKeys(List<String> vendorParameters, int sdkInt, VideoPriority priority,
                                                   Integer avcHighLevel) {
        final VideoSettings settings = new VideoSettings(0, VideoCodec.H264, 0, 0, VideoSettings.DEFAULT_BITRATE, 0,
                priority);
        final MediaCodecSessionFactory.EncoderFormat keys = MediaCodecSessionFactory.formatKeys(display(120_000),
                settings, sdkInt, true, VideoCodec.H264, avcHighLevel);
        return MediaCodecSessionFactory.encoderKeys(vendorParameters, sdkInt, priority, keys);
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
    void r11NoEncoderFormatEverAsksForAnOperatingRate() {
        for (VideoPriority priority : VideoPriority.values()) {
            for (int sdkInt : new int[] {Build.VERSION_CODES.P, Build.VERSION_CODES.R, Build.VERSION_CODES.S,
                    Build.VERSION_CODES.UPSIDE_DOWN_CAKE}) {
                final Integer highLevel = sdkInt >= Build.VERSION_CODES.Q ? Integer.valueOf(0x2000) : null;
                final Map<String, Object> values = encoderKeys(List.of(MediaCodecSessionFactory.KEY_QTI_LOW_LATENCY),
                        sdkInt, priority, highLevel);
                assertFalse(values.containsKey(MediaFormat.KEY_OPERATING_RATE),
                        "priority " + priority + " on API " + sdkInt);
                assertEquals(Integer.valueOf(120), values.get(MediaFormat.KEY_FRAME_RATE));
                assertEquals(Integer.valueOf(0), values.get(MediaFormat.KEY_PRIORITY));
            }
        }
    }

    @Test
    void r11TheLowLatencyExtensionIsSetOnlyWhenTheEncoderListsItOnAndroidTwelve() {
        final String key = MediaCodecSessionFactory.KEY_QTI_LOW_LATENCY;
        assertEquals(Integer.valueOf(1),
                encoderKeys(List.of(key), Build.VERSION_CODES.S, VideoPriority.LATENCY, null).get(key));
        assertEquals(Integer.valueOf(1),
                encoderKeys(List.of(key), Build.VERSION_CODES.S, VideoPriority.BALANCED, null).get(key));
        assertFalse(encoderKeys(List.of(key), Build.VERSION_CODES.S, VideoPriority.QUALITY, null).containsKey(key));
        assertFalse(encoderKeys(List.of("vendor.qti-ext-enc-high-bitrate.enable"), Build.VERSION_CODES.S,
                VideoPriority.LATENCY, null).containsKey(key));
        assertFalse(encoderKeys(NO_VENDOR_PARAMETERS, Build.VERSION_CODES.S, VideoPriority.LATENCY, null)
                .containsKey(key));
        assertFalse(encoderKeys(List.of(key), Build.VERSION_CODES.R, VideoPriority.LATENCY, null).containsKey(key));
    }

    @Test
    void r11TheOneTableCarriesTheFrameRateAndTheProfileTheCatalogReports() {
        final Map<String, Object> high = encoderKeys(NO_VENDOR_PARAMETERS, Build.VERSION_CODES.S, VideoPriority.LATENCY,
                0x2000);
        assertEquals(Integer.valueOf(120), high.get(MediaFormat.KEY_FRAME_RATE));
        assertEquals(Integer.valueOf(MediaCodecInfo.CodecProfileLevel.AVCProfileHigh),
                high.get(MediaFormat.KEY_PROFILE));
        assertEquals(Integer.valueOf(0x2000), high.get(MediaFormat.KEY_LEVEL));

        final Map<String, Object> plain = encoderKeys(NO_VENDOR_PARAMETERS, Build.VERSION_CODES.S,
                VideoPriority.LATENCY, null);
        assertFalse(plain.containsKey(MediaFormat.KEY_PROFILE));
        assertFalse(plain.containsKey(MediaFormat.KEY_LEVEL));
    }

    @Test
    void r11ARejectedConfigurationIsReportedWithTheEncoderNameAndTheOriginalText() {
        final EncoderLadder.Attempt attempt = new EncoderLadder.Attempt(VideoCodec.H264, "c2.qti.avc.encoder",
                new VideoSize(1080, 2400), true);
        final EncoderException failure = MediaCodecSessionFactory.encoderFailure(attempt, "configure",
                new IllegalArgumentException("the encoder rejected 1080x2400"));
        assertEquals("c2.qti.avc.encoder cannot configure 1080x2400: IllegalArgumentException "
                + "the encoder rejected 1080x2400", failure.describe());
        assertEquals(EncoderException.Kind.UNSUPPORTED, failure.kind(),
                "a size the encoder will not take is not worth trying again");
    }

    @Test
    void r11AnEncoderThatIsBusyIsToldApartFromOneThatFailed() {
        assertEquals(EncoderException.Kind.UNSUPPORTED, MediaCodecSessionFactory.kindOf(
                new IllegalArgumentException("the encoder rejected 1080x2400")),
                "a parameter the encoder will not take is not worth trying again");
        assertEquals(EncoderException.Kind.UNSUPPORTED, MediaCodecSessionFactory.kindOf(
                new UnsupportedOperationException("no such profile")));
        assertEquals(EncoderException.Kind.FAILURE, MediaCodecSessionFactory.kindOf(
                new IllegalStateException("the codec died")));
        assertEquals(EncoderException.Kind.FAILURE, MediaCodecSessionFactory.kindOf(
                new java.io.IOException("the surface went away")));
    }

    @Test
    void r10TheReportedProfileIsNamed() {
        assertEquals("High",
                MediaCodecSessionFactory.profileName("video/avc", MediaCodecInfo.CodecProfileLevel.AVCProfileHigh));
        assertEquals("8", MediaCodecSessionFactory.profileName("video/hevc", 8));
    }
}
