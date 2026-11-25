package com.gamescrcpy.server.video;

import com.gamescrcpy.protocol.Enums.VideoCodec;
import com.gamescrcpy.server.Log;
import com.gamescrcpy.server.device.EncoderCatalog;
import com.gamescrcpy.server.device.EncoderCatalog.Encoder;
import java.util.ArrayList;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Set;

public final class EncoderLadder {

    static final int[] FALLBACK_LONG_SIDES = {1920, 1600, 1280, 1024, 800};
    static final int MAX_SIZES_PER_ENCODER = 3;

    public interface SizeSupport {
        boolean supports(Encoder encoder, int width, int height);
    }

    public record Attempt(VideoCodec codec, String encoder, VideoSize size, boolean hardware) {
        @Override
        public String toString() {
            return codec.specName() + " encoder " + encoder + " at " + size;
        }
    }

    private final List<List<Encoder>> rungs = new ArrayList<>();
    private final int maxSize;
    private final SizeSupport support;
    private final String named;
    private final Set<String> skippedEncoders = new LinkedHashSet<>();
    private final List<String> skipped = new ArrayList<>();
    private boolean missing;
    private int codecIndex;
    private int encoderIndex;
    private int sizeIndex;

    public EncoderLadder(VideoCodec requested, List<Encoder> encoders, int maxSize, SizeSupport support) {
        this(requested, encoders, maxSize, support, "");
    }

    public EncoderLadder(VideoCodec requested, List<Encoder> encoders, int maxSize, SizeSupport support,
                         String wantedEncoder) {
        this.maxSize = maxSize;
        this.support = support;
        this.named = wantedEncoder;
        final List<VideoCodec> codecs = requested == VideoCodec.H264 ? List.of(requested)
                : List.of(requested, VideoCodec.H264);
        if (!wantedEncoder.isEmpty()) {
            final List<Encoder> only = new ArrayList<>();
            for (Encoder encoder : encoders) {
                if (encoder.name().equals(wantedEncoder) && codecs.contains(encoder.codec())) {
                    only.add(encoder);
                }
            }
            missing = only.isEmpty();
            if (missing) {
                final String problem = wantedEncoder + " is not an encoder of this phone that makes "
                        + requested.specName();
                skipped.add(problem);
                Log.w(problem + "; the video does not start");
            } else {
                rungs.add(List.copyOf(only));
            }
            return;
        }
        for (boolean hardware : new boolean[] {true, false}) {
            for (VideoCodec codec : codecs) {
                final List<Encoder> rung = new ArrayList<>();
                for (Encoder encoder : EncoderCatalog.forCodec(encoders, codec)) {
                    if (encoder.hardware() == hardware) {
                        rung.add(encoder);
                    }
                }
                if (!rung.isEmpty()) {
                    rungs.add(rung);
                }
            }
        }
    }

    boolean namesOneEncoder() {
        return !named.isEmpty();
    }

    boolean namesMissingEncoder() {
        return missing;
    }

    public Attempt current(int displayWidth, int displayHeight) {
        while (codecIndex < rungs.size()) {
            final List<Encoder> encoders = rungs.get(codecIndex);
            if (encoderIndex >= encoders.size()) {
                ++codecIndex;
                encoderIndex = 0;
                sizeIndex = 0;
                continue;
            }
            final Encoder encoder = encoders.get(encoderIndex);
            final List<VideoSize> sizes = sizes(encoder, displayWidth, displayHeight);
            if (sizeIndex >= sizes.size()) {
                ++encoderIndex;
                sizeIndex = 0;
                continue;
            }
            return new Attempt(encoder.codec(), encoder.name(), sizes.get(sizeIndex), encoder.hardware());
        }
        return null;
    }

    public void failed() {
        ++sizeIndex;
    }

    public void reset() {
        codecIndex = 0;
        encoderIndex = 0;
        sizeIndex = 0;
    }

    List<VideoSize> sizes(Encoder encoder, int displayWidth, int displayHeight) {
        final List<VideoSize> candidates = new ArrayList<>();
        final VideoSize requested = VideoSize.fit(displayWidth, displayHeight, maxSize, 8);
        candidates.add(requested);
        for (int longSide : FALLBACK_LONG_SIDES) {
            if (longSide < requested.longSide()) {
                candidates.add(VideoSize.fit(displayWidth, displayHeight, longSide, 16));
            }
        }
        final List<VideoSize> sizes = pick(candidates, encoder);
        if (sizes.isEmpty() && skippedEncoders.add(encoder.name())) {
            final String problem = encoder.name() + " declares support for none of " + candidates;
            skipped.add(problem);
            Log.w(problem + "; the video does not use it");
        }
        return sizes;
    }

    String skippedSizes() {
        return skipped.isEmpty() ? "" : String.join("; ", skipped);
    }

    private List<VideoSize> pick(List<VideoSize> candidates, Encoder encoder) {
        final List<VideoSize> sizes = new ArrayList<>();
        for (VideoSize size : candidates) {
            if (sizes.size() < MAX_SIZES_PER_ENCODER && !sizes.contains(size) && declared(encoder, size)) {
                sizes.add(size);
            }
        }
        return sizes;
    }

    private boolean declared(Encoder encoder, VideoSize size) {
        return support.supports(encoder, size.width(), size.height())
                || support.supports(encoder, size.height(), size.width());
    }
}