package com.gamescrcpy.server.audio;

import com.gamescrcpy.protocol.Constants;

final class AudioBitrate {

    private AudioBitrate() {
    }

    static int limit(int requested, int packetLimit) {
        return Math.min(requested, highest(packetLimit));
    }

    static int highest(int packetLimit) {
        if (packetLimit >= Integer.MAX_VALUE) {
            return Integer.MAX_VALUE;
        }
        final long rate = (long) (packetLimit - Constants.MEDIA_HEADER_SIZE) * 8 * 50 / 2;
        return (int) Math.max(0, Math.min(Integer.MAX_VALUE, rate));
    }
}
