package com.gamescrcpy.server.input;

public record TouchGeometry(int session, int displayId, int displayWidth, int displayHeight, int cropX, int cropY,
                            int cropWidth, int cropHeight) {

    private static final float FULL_SCALE = 0xFFFF;

    public TouchGeometry(int session, int displayId, int displayWidth, int displayHeight) {
        this(session, displayId, displayWidth, displayHeight, 0, 0, 0, 0);
    }

    float displayX(int x) {
        return clamp(left() + x * (float) width() / FULL_SCALE, left() + width());
    }

    float displayY(int y) {
        return clamp(top() + y * (float) height() / FULL_SCALE, top() + height());
    }

    private int left() {
        return cropWidth > 0 && cropHeight > 0 ? cropX : 0;
    }

    private int top() {
        return cropWidth > 0 && cropHeight > 0 ? cropY : 0;
    }

    private int width() {
        return cropWidth > 0 && cropHeight > 0 ? cropWidth : displayWidth;
    }

    private int height() {
        return cropWidth > 0 && cropHeight > 0 ? cropHeight : displayHeight;
    }

    private static float clamp(float value, int size) {
        return Math.max(0f, Math.min(value, size - 1));
    }
}