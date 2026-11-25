package com.gamescrcpy.server.video;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertNotNull;
import static org.junit.jupiter.api.Assertions.assertNull;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.nio.ByteBuffer;
import java.util.ArrayList;
import java.util.List;
import org.junit.jupiter.api.Test;

class BlockModelPumpTest {

    private static final long FRAME_NANOS = 1_000_000_000L;

    private static final class FakeImage implements BlockModelPump.Image {
        private final String name;
        private final long timestampNanos;
        private int closes;

        FakeImage(long timestampNanos) {
            this("frame", timestampNanos);
        }

        FakeImage(String name, long timestampNanos) {
            this.name = name;
            this.timestampNanos = timestampNanos;
        }

        @Override
        public long timestampNanos() {
            return timestampNanos;
        }

        @Override
        public void close() {
            ++closes;
        }

        boolean closed() {
            return closes > 0;
        }

        @Override
        public String toString() {
            return name;
        }
    }

    private static final class FakeTimer implements BlockModelPump.Timer {
        private final List<Long> delays = new ArrayList<>();
        private final List<Runnable> tasks = new ArrayList<>();

        @Override
        public void after(long delayNanos, Runnable task) {
            delays.add(delayNanos);
            tasks.add(task);
        }

        long nextDelay() {
            return delays.get(0);
        }

        int pending() {
            return tasks.size();
        }

        void fireNext() {
            final Runnable task = tasks.remove(0);
            delays.remove(0);
            task.run();
        }
    }

    private static final class FakeClock implements BlockModelPump.Clock {
        private long nanos = FRAME_NANOS;

        @Override
        public long nowNanos() {
            return nanos;
        }

        void advance(long amountNanos) {
            nanos += amountNanos;
        }
    }

    private final FakeTimer timer = new FakeTimer();
    private final FakeClock clock = new FakeClock();
    private final List<Integer> slots = new ArrayList<>();
    private final List<Long> stamps = new ArrayList<>();
    private final List<Runnable> posted = new ArrayList<>();
    private boolean refuse;

    private BlockModelPump.Sink sink() {
        return (slot, image, ptsUs) -> {
            if (refuse) {
                return false;
            }
            slots.add(slot);
            stamps.add(ptsUs);
            return true;
        };
    }

    private BlockModelPump pump(int maxFps) {
        return new BlockModelPump(sink(), Runnable::run, timer, clock, 3, maxFps);
    }

    private BlockModelPump pumpWithPostedDrains() {
        return new BlockModelPump(sink(), posted::add, timer, clock, 3, 0);
    }

    @Test
    void r10AFrameIsClosedOnlyAfterTheEncoderOutputsIt() {
        final BlockModelPump pump = pump(0);
        final FakeImage image = new FakeImage(FRAME_NANOS);
        pump.frame(image);
        assertEquals(List.of(), slots);

        pump.slotAvailable(0);
        assertEquals(List.of(0), slots);
        assertEquals(List.of(1_000_000L), stamps);

        pump.slotAvailable(0);
        assertFalse(image.closed());
        assertTrue(pump.output(EncodingSession.Kind.FRAME, ByteBuffer.allocate(4), 999_999, 1_000, false, 1, null,
                false));
        assertFalse(image.closed());

        pump.frame(new FakeImage(FRAME_NANOS + 8_000_000L));
        assertFalse(image.closed());

        assertTrue(pump.output(EncodingSession.Kind.FRAME, ByteBuffer.allocate(4), 1_000_000, 1_000, false, 2, null,
                false));
        assertTrue(image.closed());
    }

    @Test
    void r11NoImageIsClosedBeforeTheEncoderOutputsIt() {
        final BlockModelPump pump = pump(0);
        final List<FakeImage> images = new ArrayList<>();
        pump.slotAvailable(0);
        for (int i = 0; i < 6; ++i) {
            final FakeImage image = new FakeImage("frame " + i, FRAME_NANOS + i * 8_000_000L);
            images.add(image);
            pump.frame(image);
            pump.slotAvailable(0);
        }
        for (FakeImage image : images) {
            assertFalse(image.closed(), image + " was closed before the encoder output it");
        }
        assertEquals(6, pump.framesAwaitingOutput());

        assertTrue(pump.output(EncodingSession.Kind.FRAME, ByteBuffer.allocate(4), 1_001_000L, 1_000, false, 1, null,
                false));
        assertTrue(images.get(0).closed());
        assertFalse(images.get(1).closed());
        assertFalse(images.get(5).closed());
    }

    @Test
    void r11NoNewFrameIsTakenWhileEveryImageIsInUse() {
        final BlockModelPump pump = pump(0);
        for (int slot = 0; slot < 5; ++slot) {
            pump.slotAvailable(slot);
        }
        final List<FakeImage> images = new ArrayList<>();
        for (int i = 0; i < 5; ++i) {
            final FakeImage image = new FakeImage("frame " + i, FRAME_NANOS + i * 8_000_000L);
            images.add(image);
            pump.frame(image);
        }
        assertEquals(List.of(0, 1, 2), slots);
        assertEquals(1, pump.skippedFrames());
        assertTrue(images.get(3).closed());
        assertFalse(images.get(4).closed());

        pump.slotAvailable(0);
        assertEquals(List.of(0, 1, 2, 0), slots);
        assertEquals(1_032_000L, stamps.get(3).longValue());
        assertFalse(images.get(0).closed());
    }

    @Test
    void r11TheSessionFailsOnlyWhenTheEncoderStopsProducingOutput() {
        final BlockModelPump pump = pump(0);
        pump.slotAvailable(0);
        for (int i = 0; i < 6; ++i) {
            pump.frame(new FakeImage(FRAME_NANOS + i * 8_000_000L));
            pump.slotAvailable(0);
        }
        assertEquals(6, pump.framesAwaitingOutput());

        pump.fail("the encoder failed");
        assertThrows(EncoderException.class, () -> pump.next(EncodingSession.NO_DEADLINE));
    }

    @Test
    void adr0117OnlyTheNewestWaitingFrameIsKept() {
        final BlockModelPump pump = pump(0);
        final FakeImage older = new FakeImage(FRAME_NANOS);
        final FakeImage newer = new FakeImage(FRAME_NANOS + 8_000_000L);
        pump.frame(older);
        pump.frame(newer);
        assertTrue(older.closed());
        assertFalse(newer.closed());
        assertEquals(1, pump.skippedFrames());
        assertEquals(0, pump.droppedFrames());

        pump.slotAvailable(0);
        assertEquals(List.of(0), slots);
        assertEquals(List.of(1_008_000L), stamps);
    }

    @Test
    void adr0117AFrameWithoutATimestampIsStampedWhenItArrives() {
        final BlockModelPump pump = pump(0);
        pump.frame(new FakeImage(0));
        pump.slotAvailable(0);
        assertEquals(List.of(1_000_000L), stamps);
    }

    @Test
    void adr0117AnIdleScreenSendsItsLastFrameEveryHundredMilliseconds() throws EncoderException {
        final BlockModelPump pump = pump(0);
        pump.slotAvailable(0);
        pump.frame(new FakeImage(FRAME_NANOS));
        assertEquals(1, slots.size());
        assertEquals(1, timer.pending());
        assertEquals(BlockModelPump.REPEAT_NANOS, timer.nextDelay());
        assertTrue(pump.output(EncodingSession.Kind.FRAME, ByteBuffer.allocate(4), 1_000_000, 1_000, true, 0, null,
                false));
        final EncodingSession.Output real = pump.next(EncodingSession.NO_DEADLINE);
        assertFalse(real.repeated);
        pump.release(real);

        clock.advance(50_000_000L);
        timer.fireNext();
        assertEquals(1, slots.size());
        assertEquals(50_000_000L, timer.nextDelay());

        clock.advance(50_000_000L);
        timer.fireNext();
        assertEquals(1, slots.size(), "the idle heartbeat must not reach the encoder");
        final EncodingSession.Output beat = pump.next(EncodingSession.NO_DEADLINE);
        assertTrue(beat.repeated);
        assertEquals(1_100_000L, beat.ptsUs);
        pump.release(beat);
        assertEquals(1, timer.pending());
    }

    @Test
    void r12AnIdleScreenSendsARepeatedFrameInsteadOfEncodingTheLastOneAgain() throws EncoderException {
        final BlockModelPump pump = pump(0);
        pump.slotAvailable(0);
        pump.frame(new FakeImage(FRAME_NANOS));
        assertEquals(1, slots.size());
        assertTrue(pump.output(EncodingSession.Kind.FRAME, ByteBuffer.allocate(4), 1_000_000, 1_000, true, 0, null,
                false));
        pump.release(pump.next(EncodingSession.NO_DEADLINE));
        assertEquals(0, pump.framesAwaitingOutput());

        clock.advance(100_000_000L);
        timer.fireNext();
        assertEquals(1, slots.size(), "the idle heartbeat went to the encoder instead of out as a repeated frame");

        final EncodingSession.Output repeated = pump.next(EncodingSession.NO_DEADLINE);
        assertEquals(EncodingSession.Kind.FRAME, repeated.kind);
        assertTrue(repeated.repeated);
        assertFalse(repeated.keyFrame);
        assertNull(repeated.data);
        assertEquals(1_100_000L, repeated.ptsUs);
        pump.release(repeated);

        clock.advance(100_000_000L);
        timer.fireNext();
        final EncodingSession.Output next = pump.next(EncodingSession.NO_DEADLINE);
        assertTrue(next.repeated);
        assertEquals(1_200_000L, next.ptsUs);
        pump.release(next);
        assertEquals(1, slots.size());
        assertEquals(0, pump.framesAwaitingOutput());
    }

    @Test
    void r12ARepeatedFrameIsStampedStrictlyAfterTheFrameBeforeIt() throws EncoderException {
        final BlockModelPump pump = pump(0);
        pump.slotAvailable(0);
        pump.frame(new FakeImage(FRAME_NANOS));
        assertTrue(pump.output(EncodingSession.Kind.FRAME, ByteBuffer.allocate(4), 1_000_000, 1_000, true, 0, null,
                false));
        final EncodingSession.Output real = pump.next(EncodingSession.NO_DEADLINE);
        assertEquals(1_000_000L, real.ptsUs);
        assertFalse(real.repeated);
        pump.release(real);
        pump.slotAvailable(0);

        clock.advance(100_000_000L);
        timer.fireNext();
        final EncodingSession.Output repeated = pump.next(EncodingSession.NO_DEADLINE);
        assertTrue(repeated.repeated);
        final long repeatedPts = repeated.ptsUs;
        assertTrue(repeatedPts > 1_000_000L);
        pump.release(repeated);

        pump.requestKeyFrame();
        assertEquals(2, slots.size(), "a key frame request must still go through the encoder");
        final long queued = stamps.get(1);
        assertTrue(queued > repeatedPts, "the frame after a repeated one must be queued after it");
        assertTrue(pump.output(EncodingSession.Kind.FRAME, ByteBuffer.allocate(4), queued, queued, true, 0, null,
                false));
        final EncodingSession.Output asked = pump.next(EncodingSession.NO_DEADLINE);
        assertFalse(asked.repeated);
        assertTrue(asked.ptsUs > repeatedPts);
        pump.release(asked);
    }

    @Test
    void adr0117FramesArrivingFasterThanTheLimitAreDropped() {
        final BlockModelPump pump = pump(30);
        pump.slotAvailable(0);
        final FakeImage first = new FakeImage(FRAME_NANOS);
        pump.frame(first);
        assertEquals(1, slots.size());

        final FakeImage tooSoon = new FakeImage(FRAME_NANOS + 10_000_000L);
        pump.frame(tooSoon);
        assertTrue(tooSoon.closed());
        assertEquals(1, slots.size());
        assertEquals(1, pump.droppedFrames());
        assertEquals(0, pump.skippedFrames());

        pump.slotAvailable(0);
        final FakeImage later = new FakeImage(FRAME_NANOS + 40_000_000L);
        pump.frame(later);
        assertEquals(2, slots.size());
        assertEquals(1_040_000L, stamps.get(1).longValue());
    }

    @Test
    void adr0117NothingIsHandedOverWhilePaused() {
        final BlockModelPump pump = pump(0);
        pump.slotAvailable(0);
        pump.pause(true);
        final FakeImage ignored = new FakeImage(FRAME_NANOS);
        pump.frame(ignored);
        assertTrue(ignored.closed());
        assertEquals(List.of(), slots);
        assertEquals(0, pump.droppedFrames());
        assertEquals(0, pump.skippedFrames());

        pump.pause(false);
        pump.frame(new FakeImage(FRAME_NANOS + 8_000_000L));
        assertEquals(1, slots.size());
        assertEquals(1_008_000L, stamps.get(0).longValue());
    }

    @Test
    void r11PausingDoesNotCloseAFrameTheEncoderIsReading() {
        final BlockModelPump pump = pump(0);
        pump.slotAvailable(0);
        final FakeImage sent = new FakeImage(FRAME_NANOS);
        pump.frame(sent);
        assertEquals(1, slots.size());

        pump.pause(true);
        assertFalse(sent.closed());

        pump.slotAvailable(0);
        assertFalse(sent.closed());
        assertTrue(pump.output(EncodingSession.Kind.FRAME, ByteBuffer.allocate(4), 1_000_000, 1_000, false, 1, null,
                false));
        assertFalse(sent.closed(), "the last frame is kept to repeat while the screen is idle");

        final BlockModelPump.Closing closing = pump.close();
        assertEquals(List.of(sent), closing.images());
    }

    @Test
    void adr0117AKeyFrameRequestWithoutANewFrameRepeatsTheLastOne() {
        final BlockModelPump pump = pump(0);
        pump.slotAvailable(0);
        pump.frame(new FakeImage(FRAME_NANOS));
        assertEquals(1, slots.size());

        pump.slotAvailable(0);
        pump.requestKeyFrame();
        assertEquals(2, slots.size());
        assertEquals(List.of(1_000_000L, 1_000_001L), stamps);
    }

    @Test
    void r10AnImageSentTwiceWaitsForBothOutputs() {
        final BlockModelPump pump = pump(0);
        pump.slotAvailable(0);
        final FakeImage image = new FakeImage(FRAME_NANOS);
        pump.frame(image);
        pump.slotAvailable(0);
        pump.requestKeyFrame();
        assertEquals(List.of(1_000_000L, 1_000_001L), stamps);
        pump.slotAvailable(0);
        assertFalse(image.closed());

        assertTrue(pump.output(EncodingSession.Kind.FRAME, ByteBuffer.allocate(4), 1_000_000, 1_000, false, 1, null,
                false));
        pump.frame(new FakeImage(FRAME_NANOS + 8_000_000L));
        assertFalse(image.closed());

        assertTrue(pump.output(EncodingSession.Kind.FRAME, ByteBuffer.allocate(4), 1_000_001, 1_000, false, 2, null,
                false));
        assertTrue(image.closed());
    }

    @Test
    void r10ARepeatedFrameIsStampedWithTheTimeItIsSent() {
        final BlockModelPump pump = pump(0);
        pump.slotAvailable(0);
        pump.frame(new FakeImage(FRAME_NANOS));
        pump.slotAvailable(0);
        clock.advance(20_000_000L);
        pump.requestKeyFrame();
        assertEquals(List.of(1_000_000L, 1_020_000L), stamps);
    }

    @Test
    void r10ClosingReleasesEveryFrameWaitingForAnOutput() throws EncoderException {
        final BlockModelPump pump = pump(0);
        final List<FakeImage> images = new ArrayList<>();
        pump.slotAvailable(0);
        for (int i = 0; i < 3; ++i) {
            final FakeImage image = new FakeImage(FRAME_NANOS + i * 8_000_000L);
            images.add(image);
            pump.frame(image);
            pump.slotAvailable(0);
        }
        assertFalse(images.get(0).closed());

        final BlockModelPump.Closing closing = pump.close();
        assertEquals(3, closing.images().size());
        for (FakeImage image : images) {
            assertTrue(closing.images().contains(image), image + " was not returned for closing");
        }
        assertTrue(closing.outputs().isEmpty());
        assertEquals(EncodingSession.Kind.END, pump.next(EncodingSession.NO_DEADLINE).kind);
    }

    @Test
    void r11NothingIsClosedUntilTheCallerCleansUpAfterClose() {
        final BlockModelPump pump = pump(0);
        pump.slotAvailable(0);
        final FakeImage image = new FakeImage(FRAME_NANOS);
        pump.frame(image);
        pump.close();
        assertFalse(image.closed());
    }

    @Test
    void r10AFrameWhoseTimestampDoesNotAdvanceIsStampedJustAfterTheLastOne() {
        final BlockModelPump pump = pump(0);
        pump.slotAvailable(0);
        pump.frame(new FakeImage(FRAME_NANOS + 8_000_000L));
        pump.slotAvailable(0);
        pump.frame(new FakeImage(FRAME_NANOS + 6_000_000L));
        assertEquals(List.of(1_008_000L, 1_008_001L), stamps);
    }

    @Test
    void adr0117AnEncoderThatRefusesAFrameStopsTheSession() {
        final BlockModelPump pump = pump(0);
        pump.slotAvailable(0);
        refuse = true;
        pump.frame(new FakeImage(FRAME_NANOS));
        assertThrows(EncoderException.class, () -> pump.next(EncodingSession.NO_DEADLINE));
    }

    @Test
    void adr0117NoOutputBeforeTheDeadlineStopsTheSession() {
        final BlockModelPump pump = pump(0);
        assertThrows(EncoderException.class, () -> pump.next(clock.nowNanos() - 1));
    }

    @Test
    void anInterruptedSessionEndsAtOnce() throws EncoderException {
        final BlockModelPump pump = pump(0);
        pump.interrupt();
        assertEquals(EncodingSession.Kind.END, pump.next(EncodingSession.NO_DEADLINE).kind);
    }

    @Test
    void anOutputIsHandedOverOnceAndItsPayloadComesBackOnRelease() throws EncoderException {
        final BlockModelPump pump = pump(0);
        final ByteBuffer data = ByteBuffer.allocate(4);
        assertTrue(pump.output(EncodingSession.Kind.FRAME, data, 1_000, 2_000, true, 7, "block", false));
        final EncodingSession.Output output = pump.next(EncodingSession.NO_DEADLINE);
        assertEquals(EncodingSession.Kind.FRAME, output.kind);
        assertEquals(data, output.data);
        assertEquals(1_000, output.ptsUs);
        assertEquals(2_000, output.readyUs);
        assertTrue(output.keyFrame);
        assertEquals(7, output.index);
        assertEquals("block", output.payload);

        pump.release(output);
        assertEquals(-1, output.index);
        assertThrows(EncoderException.class, () -> pump.next(clock.nowNanos() - 1));
    }

    @Test
    void closingReturnsEveryHeldImageAndTheOutputsStillQueued() throws EncoderException {
        final BlockModelPump pump = pump(0);
        pump.slotAvailable(0);
        final FakeImage image = new FakeImage(FRAME_NANOS);
        pump.frame(image);
        assertTrue(pump.output(EncodingSession.Kind.FRAME, ByteBuffer.allocate(4), 1_000, 2_000, false, 5, "block",
                false));

        final BlockModelPump.Closing closing = pump.close();
        assertEquals(1, closing.outputs().size());
        assertEquals(5, closing.outputs().get(0).index);
        assertEquals("block", closing.outputs().get(0).payload);
        assertEquals(List.of(image), closing.images());
        assertEquals(EncodingSession.Kind.END, pump.next(EncodingSession.NO_DEADLINE).kind);
    }

    @Test
    void adr0118FramesAtTheRateLimitsIntervalAreKept() {
        final BlockModelPump pump = pump(120);
        pump.slotAvailable(0);
        final long[] offsetsUs = {0, 8_300, 16_700, 24_950, 33_400, 41_600};
        for (long offsetUs : offsetsUs) {
            pump.frame(new FakeImage(FRAME_NANOS + offsetUs * 1000));
            pump.slotAvailable(0);
        }
        assertEquals(offsetsUs.length, slots.size());
        assertEquals(0, pump.droppedFrames());
    }

    @Test
    void adr0118ARateLimitBelowTheScreenRateKeepsEveryOtherFrame() {
        final BlockModelPump pump = pump(60);
        pump.slotAvailable(0);
        for (int i = 0; i < 8; ++i) {
            pump.frame(new FakeImage(FRAME_NANOS + i * 8_333_333L));
            pump.slotAvailable(0);
        }
        assertEquals(4, slots.size());
        assertEquals(4, pump.droppedFrames());
    }

    @Test
    void adr0118AnySlotTheEncoderOffersIsUsed() {
        final BlockModelPump pump = pump(0);
        pump.slotAvailable(5);
        pump.frame(new FakeImage(FRAME_NANOS));
        assertEquals(List.of(5), slots);
    }

    @Test
    void r11ASlotAboveTheOldSixtyFourCapIsUsedLikeAnyOther() {
        final BlockModelPump pump = pump(0);
        pump.slotAvailable(130);
        pump.frame(new FakeImage(FRAME_NANOS));
        assertEquals(List.of(130), slots);

        pump.slotAvailable(130);
        assertTrue(pump.output(EncodingSession.Kind.FRAME, ByteBuffer.allocate(4), 1_000_000, 1_000, false, 1, null,
                false));
    }

    @Test
    void r11AFrameGoesOnlyToASlotTheEncoderOfferedAndGaveBack() {
        final BlockModelPump pump = pump(0);
        pump.frame(new FakeImage(FRAME_NANOS));
        assertEquals(List.of(), slots, "no slot was offered yet");

        pump.slotAvailable(2);
        assertEquals(List.of(2), slots, "the frame went to a slot the encoder never offered");
        pump.slotAvailable(0);
        pump.frame(new FakeImage(FRAME_NANOS + 8_000_000L));
        assertEquals(List.of(2, 0), slots, "an offered slot stayed unused");
    }

    @Test
    void r11TheJitterToleranceFollowsTheFrameIntervalInsteadOfAFixedTwoMilliseconds() {
        final BlockModelPump slow = pump(30);
        slow.slotAvailable(0);
        slow.frame(new FakeImage(FRAME_NANOS));
        slow.slotAvailable(0);
        slow.frame(new FakeImage(FRAME_NANOS + 28_000_000L));
        assertEquals(2, slots.size(), "a frame 28 ms after one of a 33 ms interval was dropped by a fixed 2 ms tolerance");
        assertEquals(0, slow.droppedFrames());
    }

    @Test
    void r11AShortFrameIntervalToleratesLessThanAFixedTwoMilliseconds() {
        final BlockModelPump fast = pump(240);
        fast.slotAvailable(0);
        fast.frame(new FakeImage(FRAME_NANOS));
        fast.slotAvailable(0);
        fast.frame(new FakeImage(FRAME_NANOS + 2_500_000L));
        assertEquals(1, slots.size(), "a frame 2.5 ms after one of a 4.2 ms interval is a quarter early, so it is dropped");
        assertEquals(1, fast.droppedFrames());
    }

    @Test
    void adr0118ASlotThatComesBackLetsTheInputThreadHandOverTheWaitingFrame() {
        final BlockModelPump pump = pumpWithPostedDrains();
        pump.frame(new FakeImage(FRAME_NANOS));
        assertEquals(List.of(), slots);

        pump.slotAvailable(0);
        pump.slotAvailable(1);
        assertEquals(List.of(), slots);
        assertEquals(1, posted.size());

        posted.remove(0).run();
        assertEquals(List.of(0), slots);
    }

    @Test
    void adr0118OutputsNeverWaitForTheReader() throws EncoderException {
        final BlockModelPump pump = pump(0);
        for (int i = 0; i < 12; ++i) {
            assertTrue(pump.output(EncodingSession.Kind.FRAME, ByteBuffer.allocate(4), i, i, false, i, null, false));
        }
        for (int i = 0; i < 12; ++i) {
            final EncodingSession.Output output = pump.next(EncodingSession.NO_DEADLINE);
            assertEquals(i, output.index);
            pump.release(output);
        }
    }

    @Test
    void adr0118AnOutputAfterTheSessionStoppedIsRefused() {
        final BlockModelPump pump = pump(0);
        pump.interrupt();
        assertFalse(pump.output(EncodingSession.Kind.FRAME, ByteBuffer.allocate(4), 1, 1, false, 3, null, false));
    }

    @Test
    void r11ACloseOfNothingHeldIsEmpty() {
        final BlockModelPump pump = pump(0);
        final BlockModelPump.Closing closing = pump.close();
        assertNotNull(closing);
        assertTrue(closing.images().isEmpty());
        assertTrue(closing.outputs().isEmpty());
    }
}