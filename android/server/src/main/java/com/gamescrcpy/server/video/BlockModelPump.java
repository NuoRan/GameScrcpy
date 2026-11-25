package com.gamescrcpy.server.video;

import java.nio.ByteBuffer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.List;
import java.util.TreeMap;
import java.util.TreeSet;

final class BlockModelPump {

    static final long REPEAT_NANOS = 100_000_000L;
    static final int JITTER_SHARE = 4;

    interface Image {
        long timestampNanos();

        void close();
    }

    interface Sink {
        boolean queue(int slot, Image image, long ptsUs);
    }

    interface Runner {
        void run(Runnable task);
    }

    interface Timer {
        void after(long delayNanos, Runnable task);
    }

    interface Clock {
        long nowNanos();
    }

    record Closing(List<EncodingSession.Output> outputs, List<Image> images) {
    }

    private static final class Held {
        final Image image;
        final long ptsUs;
        int holds = 1;

        Held(Image image, long ptsUs) {
            this.image = image;
            this.ptsUs = ptsUs;
        }

        Held retain() {
            ++holds;
            return this;
        }

        void release() {
            if (--holds == 0) {
                image.close();
            }
        }
    }

    private static final class Sent {
        final Held held;
        final long ptsUs;

        Sent(Held held, long ptsUs) {
            this.held = held;
            this.ptsUs = ptsUs;
        }
    }

    private final Object lock = new Object();
    private final Sink sink;
    private final Runner input;
    private final Timer timer;
    private final Clock clock;
    private final TreeMap<Integer, Sent> slotImages = new TreeMap<>();
    private final TreeSet<Integer> freeSlots = new TreeSet<>();
    private final int maxInFlight;
    private final long minIntervalUs;
    private final ArrayDeque<Sent> awaiting = new ArrayDeque<>();
    private final ArrayDeque<EncodingSession.Output> ready = new ArrayDeque<>();
    private final ArrayDeque<EncodingSession.Output> spare = new ArrayDeque<>();
    private final EncodingSession.Output end = new EncodingSession.Output();

    private Held pending;
    private Held last;
    private int inFlight;
    private long lastQueuedNanos;
    private long lastSentPtsUs = -1;
    private long desiredMinUs = -1;
    private boolean paused;
    private boolean closed;
    private boolean stopped;
    private boolean ended;
    private boolean repeatScheduled;
    private boolean drainScheduled;
    private boolean queueing;
    private boolean frameAfterRequest;
    private boolean encoded;
    private EncoderException failure;
    private EncodingSession.Output inUse;
    private long dropped;
    private long skipped;
    private long unreadable;

    BlockModelPump(Sink sink, Runner input, Timer timer, Clock clock, int maxInFlight, int maxFps) {
        this.sink = sink;
        this.input = input;
        this.timer = timer;
        this.clock = clock;
        this.maxInFlight = Math.max(1, maxInFlight);
        this.minIntervalUs = maxFps > 0 ? 1_000_000L / maxFps : 0;
    }

    void frame(Image image) {
        synchronized (lock) {
            if (closed || stopped || failure != null || paused) {
                image.close();
                return;
            }
            final long timestamp = image.timestampNanos();
            final long ptsUs = timestamp > 0 ? timestamp / 1000 : clock.nowNanos() / 1000;
            if (tooSoonLocked(ptsUs)) {
                ++dropped;
                image.close();
                return;
            }
            if (pending != null) {
                ++skipped;
                pending.release();
            }
            pending = new Held(image, ptsUs);
        }
        drain();
    }

    void skippedFrame() {
        synchronized (lock) {
            if (closed || stopped) {
                return;
            }
            ++skipped;
        }
    }

    void unreadableFrame() {
        synchronized (lock) {
            if (closed || stopped) {
                return;
            }
            ++unreadable;
        }
    }

    void slotAvailable(int slot) {
        synchronized (lock) {
            if (closed || stopped || slot < 0) {
                return;
            }
            final Sent previous = slotImages.remove(slot);
            if (previous != null) {
                --inFlight;
                awaiting.addLast(previous);
            }
            freeSlots.add(slot);
            scheduleDrainLocked();
        }
    }

    void pause(boolean newPaused) {
        synchronized (lock) {
            paused = newPaused;
            if (!newPaused) {
                scheduleDrainLocked();
            }
        }
    }

    void requestKeyFrame() {
        synchronized (lock) {
            frameAfterRequest = true;
            scheduleDrainLocked();
        }
    }

    void fail(String reason) {
        synchronized (lock) {
            if (failure == null && !closed && !stopped) {
                failure = new EncoderException(EncoderException.Kind.FAILURE, reason, null);
            }
            wakeLocked();
        }
    }

    void interrupt() {
        synchronized (lock) {
            stopped = true;
            wakeLocked();
        }
    }

    boolean output(EncodingSession.Kind kind, ByteBuffer data, long ptsUs, long readyUs, boolean keyFrame, int index,
                   Object payload, boolean lastOutput) {
        synchronized (lock) {
            if (closed || stopped || failure != null) {
                return false;
            }
            if (kind == EncodingSession.Kind.FRAME) {
                encoded = true;
                while (!awaiting.isEmpty() && awaiting.peekFirst().ptsUs <= ptsUs) {
                    awaiting.pollFirst().held.release();
                }
            }
            EncodingSession.Output out = spare.poll();
            if (out == null) {
                out = new EncodingSession.Output();
            }
            out.kind = kind;
            out.data = data;
            out.ptsUs = ptsUs;
            out.readyUs = readyUs;
            out.keyFrame = keyFrame;
            out.repeated = false;
            out.index = index;
            out.payload = payload;
            ready.add(out);
            if (lastOutput) {
                ended = true;
            }
            wakeLocked();
            return true;
        }
    }

    EncodingSession.Output next(long deadlineNanos) throws EncoderException {
        synchronized (lock) {
            while (true) {
                if (closed || stopped) {
                    return end;
                }
                if (!ready.isEmpty()) {
                    inUse = ready.poll();
                    return inUse;
                }
                if (ended) {
                    return end;
                }
                if (failure != null) {
                    throw failure;
                }
                final long remaining = deadlineNanos == EncodingSession.NO_DEADLINE
                        ? Long.MAX_VALUE : deadlineNanos - clock.nowNanos();
                if (remaining <= 0) {
                    failure = new EncoderException(EncoderException.Kind.FAILURE,
                            "no frame before the first-frame deadline", null);
                    throw failure;
                }
                try {
                    if (remaining == Long.MAX_VALUE) {
                        lock.wait();
                    } else {
                        lock.wait(remaining / 1_000_000, (int) (remaining % 1_000_000));
                    }
                } catch (InterruptedException e) {
                    Thread.currentThread().interrupt();
                    return end;
                }
            }
        }
    }

    void release(EncodingSession.Output output) {
        synchronized (lock) {
            if (output != inUse) {
                return;
            }
            inUse = null;
            output.index = -1;
            output.data = null;
            output.payload = null;
            spare.add(output);
        }
    }

    Closing close() {
        synchronized (lock) {
            closed = true;
            while (queueing) {
                try {
                    lock.wait();
                } catch (InterruptedException e) {
                    Thread.currentThread().interrupt();
                    break;
                }
            }
            final List<Held> held = new ArrayList<>();
            for (Sent sent : slotImages.values()) {
                if (sent != null && !held.contains(sent.held)) {
                    held.add(sent.held);
                }
            }
            if (pending != null && !held.contains(pending)) {
                held.add(pending);
            }
            if (last != null && !held.contains(last)) {
                held.add(last);
            }
            for (Sent sent : awaiting) {
                if (!held.contains(sent.held)) {
                    held.add(sent.held);
                }
            }
            final List<Image> images = new ArrayList<>(held.size());
            for (Held one : held) {
                images.add(one.image);
            }
            slotImages.clear();
            freeSlots.clear();
            awaiting.clear();
            inFlight = 0;
            pending = null;
            last = null;
            final List<EncodingSession.Output> leftovers = new ArrayList<>(ready);
            ready.clear();
            if (inUse != null) {
                leftovers.add(inUse);
                inUse = null;
            }
            wakeLocked();
            return new Closing(leftovers, images);
        }
    }

    long droppedFrames() {
        synchronized (lock) {
            return dropped;
        }
    }

    long skippedFrames() {
        synchronized (lock) {
            return skipped;
        }
    }

    long unreadableFrames() {
        synchronized (lock) {
            return unreadable;
        }
    }

    int framesAwaitingOutput() {
        synchronized (lock) {
            return awaiting.size();
        }
    }

    private boolean tooSoonLocked(long ptsUs) {
        if (minIntervalUs <= 0) {
            return false;
        }
        if (desiredMinUs < 0) {
            desiredMinUs = ptsUs + minIntervalUs;
            return false;
        }
        if (ptsUs < desiredMinUs - jitterToleranceUs()) {
            return true;
        }
        if (ptsUs >= desiredMinUs + minIntervalUs) {
            desiredMinUs = ptsUs + minIntervalUs;
        } else {
            desiredMinUs += minIntervalUs;
        }
        return false;
    }

    private long nextPtsLocked(long ptsUs) {
        return ptsUs > lastSentPtsUs ? ptsUs : lastSentPtsUs + 1;
    }

    private long jitterToleranceUs() {
        return minIntervalUs / JITTER_SHARE;
    }

    private void scheduleDrainLocked() {
        if (drainScheduled || closed || stopped || paused || failure != null) {
            return;
        }
        if (pending == null && !(last != null && frameAfterRequest)) {
            return;
        }
        drainScheduled = true;
        input.run(this::drain);
    }

    private void drain() {
        while (true) {
            final int slot;
            final long ptsUs;
            final Sent sent;
            synchronized (lock) {
                drainScheduled = false;
                if (closed || stopped || paused || failure != null) {
                    return;
                }
                final boolean fresh = pending != null;
                final Held candidate = fresh ? pending : last != null && frameAfterRequest ? last : null;
                if (candidate == null) {
                    if (last == null || !encoded || !repeatDueLocked()) {
                        return;
                    }
                    final long nowUs = clock.nowNanos() / 1000;
                    final long repeatPtsUs = nextPtsLocked(nowUs);
                    EncodingSession.Output out = spare.poll();
                    if (out == null) {
                        out = new EncodingSession.Output();
                    }
                    out.kind = EncodingSession.Kind.FRAME;
                    out.data = null;
                    out.ptsUs = repeatPtsUs;
                    out.readyUs = nowUs;
                    out.keyFrame = false;
                    out.repeated = true;
                    out.index = -1;
                    out.payload = null;
                    ready.add(out);
                    lastSentPtsUs = repeatPtsUs;
                    lastQueuedNanos = clock.nowNanos();
                    scheduleRepeatLocked();
                    wakeLocked();
                    continue;
                }
                slot = freeSlotLocked();
                if (slot < 0) {
                    return;
                }
                ptsUs = nextPtsLocked(fresh ? candidate.ptsUs : clock.nowNanos() / 1000);
                sent = new Sent(candidate.retain(), ptsUs);
                slotImages.put(slot, sent);
                ++inFlight;
                lastSentPtsUs = ptsUs;
                if (fresh) {
                    pending = null;
                    if (last != null) {
                        last.release();
                    }
                    last = candidate;
                }
                lastQueuedNanos = clock.nowNanos();
                frameAfterRequest = false;
                queueing = true;
            }
            final boolean accepted = sink.queue(slot, sent.held.image, ptsUs);
            synchronized (lock) {
                queueing = false;
                if (!accepted) {
                    if (slotImages.get(slot) == sent) {
                        slotImages.remove(slot);
                        --inFlight;
                        sent.held.release();
                    }
                    if (failure == null && !closed && !stopped) {
                        failure = new EncoderException(EncoderException.Kind.FAILURE, "the encoder refused a frame",
                                null);
                    }
                    wakeLocked();
                    return;
                }
                scheduleRepeatLocked();
                wakeLocked();
            }
        }
    }

    private int freeSlotLocked() {
        if (inFlight >= maxInFlight || freeSlots.isEmpty()) {
            return -1;
        }
        return freeSlots.pollFirst();
    }

    private boolean repeatDueLocked() {
        return clock.nowNanos() - lastQueuedNanos >= repeatIntervalNanos();
    }

    private long repeatIntervalNanos() {
        return minIntervalUs > 0 ? Math.max(REPEAT_NANOS, minIntervalUs * 1000) : REPEAT_NANOS;
    }

    private void scheduleRepeatLocked() {
        if (repeatScheduled || closed || stopped || failure != null) {
            return;
        }
        repeatScheduled = true;
        timer.after(REPEAT_NANOS, this::repeatTick);
    }

    private void repeatTick() {
        synchronized (lock) {
            repeatScheduled = false;
            if (closed || stopped || paused || failure != null) {
                return;
            }
            final long remaining = lastQueuedNanos + repeatIntervalNanos() - clock.nowNanos();
            if (remaining > 0) {
                repeatScheduled = true;
                timer.after(remaining, this::repeatTick);
                return;
            }
        }
        drain();
        synchronized (lock) {
            scheduleRepeatLocked();
        }
    }

    private void wakeLocked() {
        lock.notifyAll();
    }
}
