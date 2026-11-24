package com.gamescrcpy.server.video;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

import android.os.Build;
import com.gamescrcpy.protocol.Enums.VideoCodec;
import com.gamescrcpy.server.Options;
import com.gamescrcpy.server.device.DisplaySnapshot;
import org.junit.jupiter.api.Test;

class BlockModelChoiceTest {

    private static VideoSettings settings(int maxFps) {
        return new VideoSettings(0, VideoCodec.H264, 0, maxFps, VideoSettings.DEFAULT_BITRATE, 0);
    }

    @Test
    void adr0117TheBlockModelIsUsedFromAndroidElevenOn() {
        final int on = Options.BLOCK_INPUT_ON;
        assertTrue(MediaCodecSessionFactory.blockModelWanted(on, Build.VERSION_CODES.R, 60));
        assertTrue(MediaCodecSessionFactory.blockModelWanted(on, 36, 60));
        assertFalse(MediaCodecSessionFactory.blockModelWanted(on, Build.VERSION_CODES.Q, 120));
        assertFalse(MediaCodecSessionFactory.blockModelWanted(Options.BLOCK_INPUT_OFF, 34, 120));
    }

    @Test
    void adr0118OnItsOwnTheBlockModelIsUsedOnlyAboveAHundredFramesASecond() {
        final int automatic = Options.BLOCK_INPUT_AUTOMATIC;
        assertTrue(MediaCodecSessionFactory.blockModelWanted(automatic, 36, 120));
        assertTrue(MediaCodecSessionFactory.blockModelWanted(automatic, 36, 101));
        assertFalse(MediaCodecSessionFactory.blockModelWanted(automatic, 36, 100));
        assertFalse(MediaCodecSessionFactory.blockModelWanted(automatic, 36, 60));
    }

    @Test
    void adr0118ThePeakFrameRateIsTheCapOrElseTheScreensFastestMode() {
        final DisplaySnapshot idle = new DisplaySnapshot(0, 1080, 2400, 0, 0, 0, 450, 60_000, DisplaySnapshot.STATE_ON,
                0, 0, 0, 0, 120_000);
        assertEquals(120, MediaCodecSessionFactory.peakFrameRate(idle, settings(0)));
        assertEquals(60, MediaCodecSessionFactory.peakFrameRate(idle, settings(60)));
        final DisplaySnapshot plain = new DisplaySnapshot(0, 1080, 2400, 0, 0, 0, 450, 60_000,
                DisplaySnapshot.STATE_ON, 0, 0, 0, 0);
        assertEquals(60, MediaCodecSessionFactory.peakFrameRate(plain, settings(0)));
    }

    @Test
    void r10OnItsOwnTheBlockModelIsUsedAboveAHundredFramesWhicheverEncoderItIs() {
        final int automatic = Options.BLOCK_INPUT_AUTOMATIC;
        assertTrue(MediaCodecSessionFactory.blockModelWanted(automatic, 36, 120));
        assertTrue(MediaCodecSessionFactory.blockModelWanted(automatic, 36, 144));
        assertFalse(MediaCodecSessionFactory.blockModelWanted(automatic, 36, 100));

        final int on = Options.BLOCK_INPUT_ON;
        assertTrue(MediaCodecSessionFactory.blockModelWanted(on, 36, 60));
        assertFalse(MediaCodecSessionFactory.blockModelWanted(Options.BLOCK_INPUT_OFF, 36, 120));
    }

    @Test
    void r11TheBlockModelChoiceIsTheSameForEverySessionWithTheSameSettings() {
        final int automatic = Options.BLOCK_INPUT_AUTOMATIC;
        for (int session = 0; session < 5; ++session) {
            assertTrue(MediaCodecSessionFactory.blockModelWanted(automatic, 36, 120),
                    "session " + session + " did not try the block model again");
        }
    }

    @Test
    void r11ImagesHeldByTheBlockModelOutnumberTheFramesItMayHandOver() {
        assertTrue(MediaCodecSessionFactory.BLOCK_MODEL_IMAGE_COUNT
                > MediaCodecSessionFactory.BLOCK_MODEL_MAX_IN_FLIGHT + 2);
    }
}