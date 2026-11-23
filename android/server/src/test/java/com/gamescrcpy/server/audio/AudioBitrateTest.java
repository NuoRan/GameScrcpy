package com.gamescrcpy.server.audio;

import static org.junit.jupiter.api.Assertions.assertEquals;

import org.junit.jupiter.api.Test;

class AudioBitrateTest {

    @Test
    void r10ADirectDatagramCapsTheBitrateAtTheHighestRateThatFits() {
        assertEquals(233_000, AudioBitrate.highest(1_185));
        assertEquals(233_000, AudioBitrate.limit(510_000, 1_185));
        assertEquals(128_000, AudioBitrate.limit(128_000, 1_185));
    }

    @Test
    void r10AStreamingChannelLeavesTheRequestedBitrateAlone() {
        assertEquals(Integer.MAX_VALUE, AudioBitrate.highest(Integer.MAX_VALUE));
        assertEquals(510_000, AudioBitrate.limit(510_000, Integer.MAX_VALUE));
    }
}
