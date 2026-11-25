package com.gamescrcpy.server.audio;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

import com.gamescrcpy.protocol.Enums.AudioCodec;
import com.gamescrcpy.protocol.Enums.ErrorCode;
import com.gamescrcpy.server.audio.AudioCodecs.Choice;
import com.gamescrcpy.server.audio.AudioCodecs.CodecDescription;
import java.util.List;
import org.junit.jupiter.api.Test;

class AudioCodecsTest {

    private static CodecDescription encoder(String name, String... types) {
        return new CodecDescription(name, true, false, List.of(types));
    }

    private static CodecDescription decoder(String name, String... types) {
        return new CodecDescription(name, false, false, List.of(types));
    }

    @Test
    void r12TheCodecsComeInTheOrderOpusAacFlacRaw() {
        final List<Choice> choices = AudioCodecs.select(List.of(
                encoder("c2.android.flac.encoder", "audio/flac"),
                encoder("c2.qti.aac.encoder", "audio/mp4a-latm"),
                encoder("c2.android.opus.encoder", "audio/opus"),
                decoder("c2.android.opus.decoder", "audio/opus")));

        assertEquals(List.of(AudioCodec.OPUS, AudioCodec.AAC, AudioCodec.FLAC, AudioCodec.RAW),
                choices.stream().map(Choice::codec).toList());
        assertEquals(List.of("c2.android.opus.encoder"), choices.get(0).encoders());
        assertEquals(List.of("c2.qti.aac.encoder"), choices.get(1).encoders());
        assertEquals(List.of("c2.android.flac.encoder"), choices.get(2).encoders());
        assertTrue(choices.get(3).raw());
        assertTrue(choices.get(3).encoders().isEmpty());
    }

    @Test
    void r12ACodecWithoutAnEncoderOnThisPhoneIsSkippedAndRawPcmIsAlwaysLast() {
        final List<Choice> choices = AudioCodecs.select(List.of(
                encoder("c2.android.aac.encoder", "audio/mp4a-latm")));

        assertEquals(List.of(AudioCodec.AAC, AudioCodec.RAW), choices.stream().map(Choice::codec).toList());
        assertEquals(AudioCodec.RAW, AudioCodecs.select(List.of()).get(0).codec());
    }

    @Test
    void r12AnAliasIsNotCountedAsItsOwnEncoder() {
        final List<Choice> choices = AudioCodecs.select(List.of(
                new CodecDescription("c2.android.opus.encoder", true, true, List.of("audio/opus"))));

        assertEquals(List.of(AudioCodec.RAW), choices.stream().map(Choice::codec).toList());
    }

    @Test
    void r12TheFirstChoiceIsTheEncoderThatIsUsed() {
        final List<Choice> choices = AudioCodecs.select(List.of(
                encoder("c2.android.aac.encoder", "audio/mp4a-latm")));

        assertEquals(AudioCodec.AAC, AudioController.chooseCodec(choices).codec());
        assertFalse(AudioController.chooseCodec(choices).raw());
    }

    @Test
    void r12AMicrophoneRefusedByTheSystemIsReportedAsAPermissionProblemAndAnUnknownSourceAsUnsupported() {
        final AudioException denied = AudioCapture.failureFor(true, new SecurityException("no microphone"));
        assertEquals(ErrorCode.PERMISSION_DENIED, denied.code);

        final AudioException unsupported = AudioCapture.failureFor(true, new UnsupportedOperationException());
        assertEquals(ErrorCode.UNSUPPORTED_ANDROID, unsupported.code);

        final AudioException broken = AudioCapture.failureFor(false, new IllegalStateException());
        assertEquals(ErrorCode.AUDIO_CAPTURE_FAILED, broken.code);
    }
}