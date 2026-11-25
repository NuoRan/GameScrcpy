package com.gamescrcpy.server.audio;

import android.os.Build;
import com.gamescrcpy.protocol.Enums.AudioCodec;
import com.gamescrcpy.protocol.Enums.AudioSource;
import com.gamescrcpy.protocol.Enums.ErrorCode;
import com.gamescrcpy.server.Log;
import com.gamescrcpy.server.transport.MediaEndpoint;
import java.io.IOException;
import java.util.List;

public final class AudioController {

    public interface Notifier {
        void notice(ErrorCode code, String message);
    }

    private static final int DEFAULT_BITRATE = 128_000;
    private static final int MAX_BITRATE = 510_000;

    private final Notifier notifier;
    private boolean enabled;
    private int bitrate = DEFAULT_BITRATE;
    private AudioSource source = AudioSource.SYSTEM;
    private boolean duplicate;
    private MediaEndpoint channel;
    private AudioStreamer streamer;
    private int session;

    public AudioController(Notifier notifier) {
        this.notifier = notifier;
    }

    public synchronized void configure(boolean enabled, long bitrate, AudioSource source, boolean duplicate) {
        this.enabled = enabled;
        this.bitrate = bitrate > 0 ? (int) Math.min(bitrate, MAX_BITRATE) : DEFAULT_BITRATE;
        this.source = source != null ? source : AudioSource.SYSTEM;
        this.duplicate = duplicate;
        restart();
    }

    public synchronized void channelOpened(MediaEndpoint channel) {
        this.channel = channel;
        restart();
    }

    public synchronized void connectionLost() {
        stopStreaming();
        channel = null;
    }

    private void restart() {
        stopStreaming();
        if (!enabled || channel == null || Build.VERSION.SDK_INT < Build.VERSION_CODES.R) {
            return;
        }
        session = session % 65535 + 1;
        streamer = new AudioStreamer(new AudioPackets(channel::writePacket), session, bitrate,
                source == AudioSource.MICROPHONE, duplicate, chooseCodec(), notifier::notice);
        try {
            streamer.start();
        } catch (AudioException e) {
            streamer = null;
            final Throwable cause = e.getCause();
            notifier.notice(e.code, cause == null ? e.getMessage() : e.getMessage() + ": " + cause);
        } catch (IOException e) {
            streamer = null;
            Log.w("the audio channel closed while starting: " + e.getMessage());
            notifier.notice(ErrorCode.CHANNEL_UNAVAILABLE, "the audio channel closed: " + e.getMessage());
        }
    }

    static AudioCodecs.Choice chooseCodec(List<AudioCodecs.Choice> choices) {
        return choices.get(0);
    }

    private static AudioCodecs.Choice chooseCodec() {
        final List<AudioCodecs.Choice> choices;
        try {
            choices = AudioCodecs.available();
        } catch (RuntimeException e) {
            Log.w("the audio encoders of this phone cannot be listed: " + e);
            return new AudioCodecs.Choice(AudioCodec.RAW, AudioCodecs.mimeType(AudioCodec.RAW), List.of());
        }
        return chooseCodec(choices);
    }

    private void stopStreaming() {
        if (streamer != null) {
            streamer.stop();
            streamer = null;
        }
    }
}