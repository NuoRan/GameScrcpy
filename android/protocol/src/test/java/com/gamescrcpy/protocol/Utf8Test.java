package com.gamescrcpy.protocol;

import static org.junit.jupiter.api.Assertions.assertArrayEquals;
import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.nio.charset.StandardCharsets;
import org.junit.jupiter.api.Test;

class Utf8Test {

    @Test
    void aTextThatFitsIsLeftAsItIs() {
        assertEquals("the socket went away", Utf8.fit("the socket went away", 1024));
        assertEquals("", Utf8.fit("", 0));
    }

    @Test
    void aTextIsCutAtTheLastWholeCharacterThatFits() {
        final String cut = Utf8.fit("字".repeat(43), 128);
        assertEquals("字".repeat(42), cut);
        assertEquals(126, cut.getBytes(StandardCharsets.UTF_8).length);
        assertEquals("ab字", Utf8.fit("ab字字", 6));
    }

    @Test
    void aCharacterOutsideTheBasicPlaneIsNeverSplit() {
        final String smile = new String(Character.toChars(0x1F600));
        assertEquals("a", Utf8.fit("a" + smile, 4));
        assertEquals("a" + smile, Utf8.fit("a" + smile, 5));
    }

    @Test
    void aLoneSurrogateBecomesTheReplacementCharacterSoTheResultCanBeEncoded() {
        final String fitted = Utf8.fit("a\uD800b", 16);
        assertEquals("a\uFFFDb", fitted);
        assertArrayEquals(fitted.getBytes(StandardCharsets.UTF_8), Utf8.encode(fitted));
        assertTrue(Utf8.encode(Utf8.fit("\uDC00".repeat(400), 1024)).length <= 1024);
    }
}
