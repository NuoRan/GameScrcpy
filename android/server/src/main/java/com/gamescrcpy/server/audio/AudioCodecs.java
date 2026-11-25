package com.gamescrcpy.server.audio;

import android.media.MediaCodecInfo;
import android.media.MediaCodecList;
import android.os.Build;
import com.gamescrcpy.protocol.Enums.AudioCodec;
import java.util.ArrayList;
import java.util.List;

final class AudioCodecs {

    record Choice(AudioCodec codec, String mimeType, List<String> encoders) {
        boolean raw() {
            return codec == AudioCodec.RAW;
        }
    }

    record CodecDescription(String name, boolean encoder, boolean alias, List<String> mimeTypes) {
    }

    private static final AudioCodec[] WANTED = {AudioCodec.OPUS, AudioCodec.AAC, AudioCodec.FLAC};

    private AudioCodecs() {
    }

    static String mimeType(AudioCodec codec) {
        return switch (codec) {
            case OPUS -> "audio/opus";
            case AAC -> "audio/mp4a-latm";
            case FLAC -> "audio/flac";
            case RAW -> "audio/raw";
        };
    }

    static List<Choice> available() {
        final List<CodecDescription> descriptions = new ArrayList<>();
        final boolean modern = Build.VERSION.SDK_INT >= 29;
        for (MediaCodecInfo info : new MediaCodecList(MediaCodecList.REGULAR_CODECS).getCodecInfos()) {
            descriptions.add(new CodecDescription(info.getName(), info.isEncoder(),
                    modern && info.isAlias(), List.of(info.getSupportedTypes())));
        }
        return select(descriptions);
    }

    static List<Choice> select(List<CodecDescription> descriptions) {
        final List<Choice> choices = new ArrayList<>();
        for (AudioCodec codec : WANTED) {
            final String mime = mimeType(codec);
            final List<String> names = new ArrayList<>();
            for (CodecDescription description : descriptions) {
                if (description.encoder() && !description.alias() && description.mimeTypes().contains(mime)) {
                    names.add(description.name());
                }
            }
            if (!names.isEmpty()) {
                choices.add(new Choice(codec, mime, List.copyOf(names)));
            }
        }
        choices.add(new Choice(AudioCodec.RAW, mimeType(AudioCodec.RAW), List.of()));
        return choices;
    }
}
