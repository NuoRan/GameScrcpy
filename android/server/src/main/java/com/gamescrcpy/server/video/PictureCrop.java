package com.gamescrcpy.server.video;

import com.gamescrcpy.server.device.DisplaySnapshot;

public record PictureCrop(int x, int y, int width, int height) {

    public static final PictureCrop WHOLE = new PictureCrop(0, 0, 0, 0);

    public static PictureCrop of(VideoSettings settings) {
        if (settings.cropWidth() <= 0 || settings.cropHeight() <= 0) {
            return WHOLE;
        }
        return new PictureCrop(settings.cropX(), settings.cropY(), settings.cropWidth(), settings.cropHeight());
    }

    public boolean crops() {
        return width > 0 && height > 0;
    }

    public String problemFor(DisplaySnapshot display) {
        if (!crops()) {
            return null;
        }
        final int naturalWidth = (display.rotation() & 1) == 0 ? display.width() : display.height();
        final int naturalHeight = (display.rotation() & 1) == 0 ? display.height() : display.width();
        if (x + width > naturalWidth || y + height > naturalHeight) {
            return "the crop " + width + "x" + height + " at " + x + "," + y + " does not fit the "
                    + naturalWidth + "x" + naturalHeight + " display";
        }
        return null;
    }

    public PictureCrop turned(int rotation) {
        if (!crops()) {
            return WHOLE;
        }
        return (rotation & 1) != 0 ? new PictureCrop(y, x, height, width) : this;
    }
}