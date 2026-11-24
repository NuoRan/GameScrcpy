package com.gamescrcpy.server.video;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

import org.junit.jupiter.api.Test;

class ReleasesTest {

    @Test
    void r11AStepThatFailsIsRememberedWithItsNameAndTheRestStillRuns() {
        final Releases releases = new Releases("c2.avc.encoder: the block model");
        final StringBuilder ran = new StringBuilder();
        releases.run("the display projection", () -> ran.append("projection "));
        releases.run("the image reader", () -> {
            throw new IllegalStateException("already closed");
        });
        releases.run("the encoder", () -> ran.append("encoder"));
        assertEquals("projection encoder", ran.toString());
        assertTrue(releases.failed());
        assertTrue(releases.description().contains("the image reader"));
        assertTrue(releases.description().contains("already closed"));
        assertFalse(releases.description().contains("the encoder"));
    }

    @Test
    void r11ASessionWhosePartsAllGoAwaySaysNothing() {
        final Releases releases = new Releases("encoded");
        releases.run("the encoder", () -> {
        });
        assertFalse(releases.failed());
        assertEquals("", releases.description());
    }
}