package com.gamescrcpy.server.video;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertNotNull;
import static org.junit.jupiter.api.Assertions.assertNull;

import com.gamescrcpy.protocol.Enums.VideoCodec;
import com.gamescrcpy.protocol.Enums.VideoPriority;
import com.gamescrcpy.server.device.DisplaySnapshot;
import org.junit.jupiter.api.Test;

class PictureCropTest {

    private static DisplaySnapshot display(int width, int height, int rotation) {
        return new DisplaySnapshot(1, width, height, rotation, 0, 0, 420, 60_000, DisplaySnapshot.STATE_ON, 0, 0, 0,
                0);
    }

    private static VideoSettings settings(int x, int y, int width, int height) {
        return new VideoSettings(1, VideoCodec.H264, 0, 0, 8_000_000, 0, VideoPriority.BALANCED, "", x, y, width,
                height);
    }

    @Test
    void r12NoWidthOrNoHeightCropsNothingAndThePictureIsTheWholeDisplay() {
        assertEquals(PictureCrop.WHOLE, PictureCrop.of(settings(10, 20, 0, 100)));
        assertEquals(PictureCrop.WHOLE, PictureCrop.of(settings(10, 20, 100, 0)));
        assertEquals(PictureCrop.WHOLE, PictureCrop.of(settings(0, 0, 0, 0)));
        assertNull(PictureCrop.WHOLE.problemFor(display(1080, 2400, 0)));
        assertEquals(PictureCrop.WHOLE, PictureCrop.WHOLE.turned(1));
    }

    @Test
    void r12ACropInsideTheNaturalDisplayFitsInEveryRotation() {
        final PictureCrop crop = PictureCrop.of(settings(0, 240, 1080, 1440));
        assertNull(crop.problemFor(display(1080, 2400, 0)));
        assertNull(crop.problemFor(display(2400, 1080, 1)));
        assertNull(crop.problemFor(display(1080, 2400, 2)));
        assertNull(crop.problemFor(display(2400, 1080, 3)));
    }

    @Test
    void r12ACropThatLeavesTheNaturalDisplayDoesNotFit() {
        final PictureCrop crop = PictureCrop.of(settings(100, 0, 1000, 2400));
        final String problem = crop.problemFor(display(1080, 2400, 0));
        assertNotNull(problem);
        assertEquals("the crop 1000x2400 at 100,0 does not fit the 1080x2400 display", problem);
        final PictureCrop tall = PictureCrop.of(settings(0, 100, 1080, 2400));
        assertNotNull(tall.problemFor(display(1080, 2400, 0)));
    }

    @Test
    void r12TheNaturalCropSwapsSidesWhenTheDisplayIsTurnedSideways() {
        final PictureCrop crop = PictureCrop.of(settings(120, 240, 800, 1200));
        assertEquals(crop, crop.turned(0));
        assertEquals(crop, crop.turned(2));
        assertEquals(new PictureCrop(240, 120, 1200, 800), crop.turned(1));
        assertEquals(new PictureCrop(240, 120, 1200, 800), crop.turned(3));
    }

    @Test
    void r12TheCropIsCheckedAgainstTheNaturalDisplaySizeWhateverTheCurrentRotation() {
        final PictureCrop crop = PictureCrop.of(settings(0, 400, 900, 2000));
        assertNull(crop.problemFor(display(1080, 2400, 0)), "1080x2400 natural holds it");
        assertNull(crop.problemFor(display(1080, 2400, 2)), "a turn does not change the natural size");
        assertNull(crop.problemFor(display(2400, 1080, 1)), "a sideways logical size is 1080x2400 natural");
        assertNotNull(crop.problemFor(display(2400, 1080, 0)), "2400x1080 natural does not hold it");
    }
}