package com.gamescrcpy.server.video;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertNull;
import static org.junit.jupiter.api.Assertions.assertTrue;

import com.gamescrcpy.protocol.Enums.MediaKind;
import com.gamescrcpy.protocol.Enums.VideoCodec;
import com.gamescrcpy.protocol.Enums.VideoPriority;
import com.gamescrcpy.protocol.Media;
import com.gamescrcpy.protocol.Messages.VideoSessionInfo;
import com.gamescrcpy.server.device.EncoderCatalog.Encoder;
import com.gamescrcpy.server.video.FakeEncoding.Script;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.util.Collections;
import java.util.List;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.Test;

class VideoStreamerTest {

    private final FakeEncoding.Factory factory = new FakeEncoding.Factory();
    private final FakeEncoding.Channel channel = new FakeEncoding.Channel();
    private final FakeEncoding.Listener listener = new FakeEncoding.Listener();
    private final FakeEncoding.Displays displays = new FakeEncoding.Displays();
    private VideoStreamer streamer;
    private Thread thread;

    private static VideoSettings settings(VideoCodec codec) {
        return new VideoSettings(0, codec, 0, 0, 8_000_000, 0);
    }

    private void start(VideoSettings settings, List<Encoder> encoders, boolean paused) {
        start(settings, encoders, paused, channel);
    }

    private void start(VideoSettings settings, List<Encoder> encoders, boolean paused, VideoPackets.Sink sink) {
        streamer = new VideoStreamer(factory, encoders, (e, w, h) -> true, displays, sink, new SessionCounter(),
                listener, settings, paused, TimeUnit.SECONDS.toNanos(1));
        thread = new Thread(streamer, "test-video");
        thread.start();
    }

    private void start(VideoCodec codec) {
        start(settings(codec), FakeEncoding.ENCODERS, false);
    }

    private VideoSessionInfo expectSession(int number) throws InterruptedException {
        final Media.Packet packet = channel.next();
        assertEquals(MediaKind.SESSION, packet.header.kind);
        assertEquals(number, packet.header.session);
        return (VideoSessionInfo) packet.session;
    }

    private Media.Packet expect(MediaKind kind) throws InterruptedException {
        final Media.Packet packet = channel.next();
        assertEquals(kind, packet.header.kind);
        return packet;
    }

    private static void awaitFirstFrameHandled(FakeEncoding.Session session) throws InterruptedException {
        session.awaitDeadline();
        session.awaitDeadline();
    }

    private void awaitEnd() throws InterruptedException {
        thread.join(TimeUnit.SECONDS.toMillis(FakeEncoding.WAIT_SECONDS));
        assertFalse(thread.isAlive(), "the streamer did not stop");
    }

    private static int keyFrameCalls(FakeEncoding.Session session) {
        synchronized (session.calls) {
            return Collections.frequency(session.calls, "keyFrame");
        }
    }

    private static final class BlockingSink implements VideoPackets.Sink {
        final CountDownLatch writing = new CountDownLatch(1);
        final CountDownLatch release = new CountDownLatch(1);

        @Override
        public void write(byte[] header, ByteBuffer payload) throws IOException {
            writing.countDown();
            try {
                release.await(FakeEncoding.WAIT_SECONDS, TimeUnit.SECONDS);
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
            }
            throw new IOException("the video channel closed");
        }
    }

    @AfterEach
    void stop() throws InterruptedException {
        if (streamer != null) {
            streamer.stop();
            awaitEnd();
        }
    }

    @Test
    void streamsSessionThenConfigThenFrames() throws Exception {
        factory.then(new Script().config().frame(1_000, true, 0x65).frame(2_000, false, 0x01));
        start(VideoCodec.H264);

        final VideoSessionInfo info = expectSession(1);
        assertEquals(VideoCodec.H264, info.codec);
        assertEquals(1080, info.frameWidth);
        assertEquals(2400, info.frameHeight);
        assertEquals(2400, info.displayHeight);
        expect(MediaKind.CONFIG);
        final Media.Packet key = expect(MediaKind.FRAME);
        assertTrue(key.header.keyFrame);
        assertFalse(key.header.discardable);
        assertEquals(1_000, key.header.ptsUs);
        assertEquals(FakeEncoding.ENCODE_DELAY_US, key.header.encodeDelayUs);
        final Media.Packet nonReference = expect(MediaKind.FRAME);
        assertFalse(nonReference.header.keyFrame);
        assertTrue(nonReference.header.discardable);
        assertEquals(1, listener.sessions.poll(FakeEncoding.WAIT_SECONDS, TimeUnit.SECONDS));
        assertEquals("avc.hw", factory.attempts.get(0).encoder());
    }

    @Test
    void configurationFailuresWalkTheLadderAndAreReported() throws Exception {
        factory.fail("too big").fail("still too big").then(new Script().frame(1, true, 0x65));
        start(VideoCodec.H264);

        expectSession(1);
        assertEquals("warning encoderFailure: h264 encoder avc.hw at 1080x2400 failed (cannot start the encoder: "
                + "IllegalStateException too big); trying h264 encoder avc.hw at 864x1920", listener.nextNotice());
        assertTrue(listener.nextNotice().endsWith("trying h264 encoder avc.hw at 720x1600"));
        assertEquals(3, factory.attempts.size());
    }

    @Test
    void encoderWithoutFirstFrameTimesOutAndFallsBack() throws Exception {
        final Script silent = new Script();
        silent.silent = true;
        factory.then(silent).then(new Script().frame(1, true, 0x65));
        start(VideoCodec.H264);

        expectSession(1);
        assertTrue(listener.nextNotice().contains("failed (no frame within 1000 ms); trying h264 encoder avc.hw at 864x1920"));
        expectSession(2);
        assertTrue(factory.awaitOpened().closed);
        expect(MediaKind.FRAME);
    }

    @Test
    void exhaustedLadderReportsTheLastFailureAndEnds() throws Exception {
        factory.fail("first").fail("second").fail("third");
        start(settings(VideoCodec.H264), List.of(FakeEncoding.AVC_HW), false);

        listener.nextNotice();
        listener.nextNotice();
        assertEquals("error encoderFailure: no video encoder works on this device; last failure: h264 encoder avc.hw at "
                + "720x1600: cannot start the encoder: IllegalStateException third", listener.nextNotice());
        awaitEnd();
    }

    @Test
    void rotationStartsANewSessionWithTheSameEncoder() throws Exception {
        factory.then(new Script().frame(1, true, 0x65)).then(new Script().frame(2, true, 0x65));
        start(VideoCodec.H264);
        expectSession(1);
        expect(MediaKind.FRAME);
        final FakeEncoding.Session first = factory.awaitOpened();

        streamer.displayChanged(displays.current.get());
        displays.current.set(FakeEncoding.display(2400, 1080, 1, true));
        streamer.displayChanged(displays.current.get());

        final VideoSessionInfo rotated = expectSession(2);
        assertEquals(2400, rotated.frameWidth);
        assertEquals(1080, rotated.frameHeight);
        assertEquals(1, rotated.rotation);
        assertTrue(first.closed);
        assertEquals("avc.hw", factory.attempts.get(1).encoder());
    }

    @Test
    void newCodecRebuildsTheLadder() throws Exception {
        factory.then(new Script().frame(1, true, 0x65)).then(new Script().frame(2, true, 0x26));
        start(VideoCodec.H264);
        expectSession(1);
        expect(MediaKind.FRAME);

        streamer.updateSettings(settings(VideoCodec.H265));
        assertEquals(VideoCodec.H265, expectSession(2).codec);
        assertEquals("hevc.hw", factory.attempts.get(1).encoder());
    }

    @Test
    void r11AnEncoderThatFailsWhileStreamingGivesWayToTheNextAttemptAtOnce() throws Exception {
        final Script dying = new Script().frame(1, true, 0x65);
        dying.failAfterOutputs = true;
        final Script dyingAgain = new Script().frame(2, true, 0x65);
        dyingAgain.failAfterOutputs = true;
        factory.then(dying).then(dyingAgain);
        start(VideoCodec.H264);

        expectSession(1);
        expect(MediaKind.FRAME);
        assertTrue(listener.nextNotice().endsWith("failed (scripted failure: IllegalStateException codec died); "
                + "trying h264 encoder avc.hw at 864x1920"));
        expectSession(2);
        expect(MediaKind.FRAME);
        assertTrue(listener.nextNotice().endsWith("failed (scripted failure: IllegalStateException codec died); "
                + "trying h264 encoder avc.hw at 720x1600"));
        for (int opened = 0; opened < 3; ++opened) {
            factory.awaitOpened();
        }
        assertEquals(3, factory.attempts.size());
        assertEquals("864x1920", factory.attempts.get(1).size().toString(),
                "a failure after a frame moves down the ladder instead of restarting the same picture size");
    }

    @Test
    void r11AnEncoderThatSaysItIsBusyIsTriedOnceMoreBeforeTheLadderGivesWay() throws Exception {
        final Script busy = new Script().frame(1, true, 0x65);
        busy.failKind = EncoderException.Kind.BUSY;
        busy.failAfterOutputs = true;
        factory.then(busy).then(new Script().frame(2, true, 0x65));
        start(VideoCodec.H264);

        expectSession(1);
        expect(MediaKind.FRAME);
        assertTrue(listener.nextNotice().endsWith("is busy (scripted failure: IllegalStateException codec died); "
                + "trying it once more"));
        expectSession(2);
        expect(MediaKind.FRAME);
        assertEquals(factory.attempts.get(0), factory.attempts.get(1));
        assertEquals(2, factory.attempts.size());
    }

    @Test
    void r11TheBusyRetryIsSpentOnceForTheSameAttempt() throws Exception {
        final Script busy = new Script().frame(1, true, 0x65);
        busy.failKind = EncoderException.Kind.BUSY;
        busy.failAfterOutputs = true;
        final Script busyAgain = new Script().frame(2, true, 0x65);
        busyAgain.failKind = EncoderException.Kind.BUSY;
        busyAgain.failAfterOutputs = true;
        factory.then(busy).then(busyAgain).then(new Script().frame(3, true, 0x65));
        start(VideoCodec.H264);

        expectSession(1);
        expect(MediaKind.FRAME);
        assertTrue(listener.nextNotice().contains("is busy"));
        expectSession(2);
        expect(MediaKind.FRAME);
        assertTrue(listener.nextNotice().endsWith("failed (scripted failure: IllegalStateException codec died); "
                + "trying h264 encoder avc.hw at 864x1920"));
        for (int opened = 0; opened < 3; ++opened) {
            factory.awaitOpened();
        }
        assertEquals(3, factory.attempts.size());
    }

    @Test
    void r11ASoftwareEncoderGetsLongerForItsFirstFrameThanAHardwareOne() throws Exception {
        final Script silent = new Script();
        silent.silent = true;
        factory.then(silent);
        start(settings(VideoCodec.H264), List.of(FakeEncoding.AVC_SW), false);

        expectSession(1);
        final FakeEncoding.Session software = factory.awaitOpened();
        final long deadline = software.awaitDeadline();
        assertTrue(deadline != EncodingSession.NO_DEADLINE);
        assertEquals("avc.sw", factory.attempts.get(0).encoder());
        final long left = deadline - System.nanoTime();
        assertTrue(left > TimeUnit.MILLISECONDS.toNanos(1_500) && left < TimeUnit.SECONDS.toNanos(2),
                "a software encoder starts slowly, so its first frame is due after twice the hardware timeout");
    }

    @Test
    void r11ABrokenChannelIsReported() throws Exception {
        channel.broken = true;
        start(VideoCodec.H264);
        awaitEnd();
        assertEquals("warning channelUnavailable: the video channel closed: channel closed", listener.nextNotice());
        assertTrue(factory.awaitOpened().closed);
    }

    @Test
    void r11AStoppedStreamerIsNotReported() throws Exception {
        factory.then(new Script().frame(1_000, true, 0x65));
        final BlockingSink sink = new BlockingSink();
        start(settings(VideoCodec.H264), FakeEncoding.ENCODERS, false, sink);
        assertTrue(sink.writing.await(FakeEncoding.WAIT_SECONDS, TimeUnit.SECONDS));

        streamer.stop();
        sink.release.countDown();
        awaitEnd();

        assertNull(listener.notices.poll(300, TimeUnit.MILLISECONDS));
        assertTrue(factory.awaitOpened().closed);
    }

    @Test
    void r11AnEncoderWhoseSizesAreAllUndeclaredIsNamedInTheFailure() throws Exception {
        streamer = new VideoStreamer(factory, List.of(FakeEncoding.AVC_HW), (e, w, h) -> false, displays, channel,
                new SessionCounter(), listener, settings(VideoCodec.H264), false, TimeUnit.SECONDS.toNanos(1));
        thread = new Thread(streamer, "test-video");
        thread.start();

        final String notice = listener.nextNotice();
        assertTrue(notice.startsWith("error encoderFailure: no video encoder works on this device; "),
                notice);
        assertTrue(notice.contains("avc.hw declares support for none of [1080x2400"), notice);
        assertTrue(notice.endsWith("]"), notice);
        awaitEnd();
    }

    @Test
    void noFirstFrameDeadlineWhileTheDisplayIsOff() throws Exception {
        displays.current.set(FakeEncoding.display(1080, 2400, 0, false));
        final Script silent = new Script();
        silent.silent = true;
        factory.then(silent);
        start(VideoCodec.H264);

        expectSession(1);
        assertEquals(EncodingSession.NO_DEADLINE, factory.awaitOpened().awaitDeadline());
    }

    @Test
    void controlsReachTheRunningSession() throws Exception {
        factory.then(new Script());
        start(settings(VideoCodec.H264), FakeEncoding.ENCODERS, true);
        expectSession(1);
        final FakeEncoding.Session session = factory.awaitOpened();
        assertEquals(EncodingSession.NO_DEADLINE, session.awaitDeadline());

        assertTrue(streamer.setBitrate(4_000_000));
        streamer.requestKeyFrame();
        streamer.setPaused(false);
        assertEquals(List.of("paused true", "bitrate 4000000", "keyFrame", "paused false", "keyFrame"),
                List.copyOf(session.calls));
    }

    @Test
    void r10AnEncoderThatRefusesABitRateChangeTellsTheCaller() throws Exception {
        factory.then(new Script());
        start(settings(VideoCodec.H264), FakeEncoding.ENCODERS, true);
        expectSession(1);
        final FakeEncoding.Session session = factory.awaitOpened();
        assertEquals(EncodingSession.NO_DEADLINE, session.awaitDeadline());

        session.refusesBitrate = true;
        assertFalse(streamer.setBitrate(4_000_000));
        assertTrue(session.calls.contains("bitrate 4000000"), session.calls.toString());
    }

    @Test
    void r10KeyFrameRequestsWithinHalfASecondAreMerged() throws Exception {
        factory.then(new Script());
        start(settings(VideoCodec.H264), FakeEncoding.ENCODERS, true);
        expectSession(1);
        final FakeEncoding.Session session = factory.awaitOpened();
        assertEquals(EncodingSession.NO_DEADLINE, session.awaitDeadline());

        streamer.requestKeyFrame();
        streamer.requestKeyFrame();
        streamer.requestKeyFrame();
        assertEquals(1, keyFrameCalls(session));
    }

    @Test
    void r10AKeyFrameOutputLetsTheNextRequestGoOutAtOnce() throws Exception {
        factory.then(new Script().frame(1_000, true, 0x65));
        start(VideoCodec.H264);

        expectSession(1);
        expect(MediaKind.FRAME);
        final FakeEncoding.Session session = factory.awaitOpened();

        streamer.requestKeyFrame();
        assertEquals(1, keyFrameCalls(session));

        session.queue.add(FakeEncoding.frame(2_000, true, 0x65));
        session.queue.add(FakeEncoding.frame(3_000, false, 0x41));
        expect(MediaKind.FRAME);
        expect(MediaKind.FRAME);

        streamer.requestKeyFrame();
        assertEquals(2, keyFrameCalls(session));
    }

    @Test
    void r12ARepeatedFrameGoesOutWithoutPayloadAndWithoutWaitingForTheEncoder() throws Exception {
        factory.then(new Script().frame(1_000, true, 0x65));
        start(VideoCodec.H264);

        expectSession(1);
        expect(MediaKind.FRAME);
        final FakeEncoding.Session session = factory.awaitOpened();

        session.queue.add(FakeEncoding.repeated(1_100_000));

        final Media.Packet beat = expect(MediaKind.FRAME);
        assertTrue(beat.header.repeated);
        assertFalse(beat.header.keyFrame);
        assertTrue(beat.header.discardable);
        assertEquals(0, beat.header.size);
        assertEquals(1_100_000L, beat.header.ptsUs);
        assertEquals(0, beat.header.encodeDelayUs);
    }

    @Test
    void r12ARepeatedFrameIsNotTheFirstFrameTheFirstFrameDeadlineWaitsFor() throws Exception {
        factory.then(new Script());
        start(VideoCodec.H264);

        expectSession(1);
        final FakeEncoding.Session session = factory.awaitOpened();
        assertTrue(session.awaitDeadline() != EncodingSession.NO_DEADLINE);

        session.queue.add(FakeEncoding.repeated(1_100_000));
        expect(MediaKind.FRAME);
        assertTrue(session.awaitDeadline() != EncodingSession.NO_DEADLINE,
                "a repeated frame stood in for the first frame, so a silent encoder would never time out");
    }

    @Test
    void r12AKeyFrameAskedForWhileThePictureStandsStillIsAFrameFromTheEncoder() throws Exception {
        factory.then(new Script().frame(1_000, true, 0x65));
        start(VideoCodec.H264);

        expectSession(1);
        expect(MediaKind.FRAME);
        final FakeEncoding.Session session = factory.awaitOpened();

        session.queue.add(FakeEncoding.repeated(1_100_000));
        expect(MediaKind.FRAME);

        streamer.requestKeyFrame();
        assertEquals(1, keyFrameCalls(session));
        session.queue.add(FakeEncoding.frame(1_200_000, true, 0x65));
        final Media.Packet key = expect(MediaKind.FRAME);
        assertFalse(key.header.repeated);
        assertTrue(key.header.keyFrame);
    }

    @Test
    void r10ARequestGoesOutAgainAfterHalfASecondWithoutAKeyFrame() throws Exception {
        factory.then(new Script().frame(1_000, true, 0x65));
        start(VideoCodec.H264);

        expectSession(1);
        expect(MediaKind.FRAME);
        final FakeEncoding.Session session = factory.awaitOpened();

        streamer.requestKeyFrame();
        assertEquals(1, keyFrameCalls(session));
        TimeUnit.MICROSECONDS.sleep(VideoStreamer.KEY_FRAME_REQUEST_MERGE_US + 50_000);
        streamer.requestKeyFrame();
        assertEquals(2, keyFrameCalls(session));
    }

    @Test
    void r10TwoSecondsOfFramesWithoutAKeyFrameFallBackToTenSecondKeyFramesInThisSession() throws Exception {
        factory.then(new Script().frame(1_000, true, 0x65)).then(new Script().frame(9_000, true, 0x65));
        start(VideoCodec.H264);

        expectSession(1);
        expect(MediaKind.FRAME);
        final FakeEncoding.Session ignoring = factory.awaitOpened();
        assertTrue(ignoring.keyFramesOnRequest);
        awaitFirstFrameHandled(ignoring);

        streamer.requestKeyFrame();
        ignoring.queue.add(FakeEncoding.frame(2_000_000, false, 0x41));
        ignoring.queue.add(FakeEncoding.frame(3_000_000, false, 0x41));
        ignoring.queue.add(FakeEncoding.frame(4_000_000, false, 0x41));
        for (int i = 0; i < 3; ++i) {
            expect(MediaKind.FRAME);
        }
        assertTrue(listener.nextNotice().contains("did not answer 2 key-frame requests"));
        expectSession(2);
        final FakeEncoding.Session fallback = factory.awaitOpened();
        assertFalse(fallback.keyFramesOnRequest);
        assertTrue(ignoring.closed);
    }

    @Test
    void r11AKeyFrameFailureIsForgottenWhenTheEncoderSettingsChange() throws Exception {
        factory.then(new Script().frame(1_000, true, 0x65)).then(new Script().frame(9_000, true, 0x65));
        start(VideoCodec.H264);

        expectSession(1);
        expect(MediaKind.FRAME);
        final FakeEncoding.Session ignoring = factory.awaitOpened();
        awaitFirstFrameHandled(ignoring);
        streamer.requestKeyFrame();
        ignoring.queue.add(FakeEncoding.frame(2_000_000, false, 0x41));
        ignoring.queue.add(FakeEncoding.frame(3_000_000, false, 0x41));
        ignoring.queue.add(FakeEncoding.frame(4_000_000, false, 0x41));
        for (int i = 0; i < 3; ++i) {
            expect(MediaKind.FRAME);
        }
        assertTrue(listener.nextNotice().contains("did not answer 2 key-frame requests"));
        expectSession(2);
        assertFalse(factory.awaitOpened().keyFramesOnRequest);
        expect(MediaKind.FRAME);

        streamer.updateSettings(new VideoSettings(0, VideoCodec.H264, 0, 30, 8_000_000, 0));
        expectSession(3);
        assertTrue(factory.awaitOpened().keyFramesOnRequest,
                "a new frame rate must ask the encoder for key frames again");
    }

    @Test
    void r11AKeyFrameFailureStaysInsideTheSettingsItWasFoundWith() throws Exception {
        factory.then(new Script().frame(1_000, true, 0x65)).then(new Script().frame(9_000, true, 0x65))
                .then(new Script().frame(17_000, true, 0x65));
        start(VideoCodec.H264);

        expectSession(1);
        expect(MediaKind.FRAME);
        final FakeEncoding.Session ignoring = factory.awaitOpened();
        awaitFirstFrameHandled(ignoring);
        streamer.requestKeyFrame();
        ignoring.queue.add(FakeEncoding.frame(2_000_000, false, 0x41));
        ignoring.queue.add(FakeEncoding.frame(3_000_000, false, 0x41));
        ignoring.queue.add(FakeEncoding.frame(4_000_000, false, 0x41));
        for (int i = 0; i < 3; ++i) {
            expect(MediaKind.FRAME);
        }
        assertTrue(listener.nextNotice().contains("did not answer 2 key-frame requests"));

        expectSession(2);
        assertFalse(factory.awaitOpened().keyFramesOnRequest,
                "the same settings keep the same decision instead of asking again every session");
        expect(MediaKind.FRAME);

        streamer.displayChanged(displays.current.get());
        displays.current.set(FakeEncoding.display(2400, 1080, 1, true));
        streamer.displayChanged(displays.current.get());
        expectSession(3);
        assertTrue(factory.awaitOpened().keyFramesOnRequest,
                "a picture of another size is encoded with other settings, so its encoder is asked again");
    }

    @Test
    void r10AKeyFrameInTheMiddleClearsTheUnresponsiveCount() throws Exception {
        factory.then(new Script().frame(1_000, true, 0x65));
        start(VideoCodec.H264);

        expectSession(1);
        expect(MediaKind.FRAME);
        final FakeEncoding.Session answering = factory.awaitOpened();
        awaitFirstFrameHandled(answering);

        streamer.requestKeyFrame();
        answering.queue.add(FakeEncoding.frame(2_000_000, false, 0x41));
        answering.queue.add(FakeEncoding.frame(3_100_000, false, 0x41));
        answering.queue.add(FakeEncoding.frame(3_200_000, true, 0x65));
        answering.queue.add(FakeEncoding.frame(3_300_000, false, 0x41));
        for (int i = 0; i < 4; ++i) {
            expect(MediaKind.FRAME);
        }

        streamer.requestKeyFrame();
        answering.queue.add(FakeEncoding.frame(4_300_000, false, 0x41));
        answering.queue.add(FakeEncoding.frame(5_400_000, false, 0x41));
        for (int i = 0; i < 2; ++i) {
            expect(MediaKind.FRAME);
        }
        assertFalse(answering.closed);
        assertEquals(1, factory.attempts.size());
    }

    @Test
    void r11ABlockModelFallbackIsReportedWithItsReason() throws Exception {
        final Script broken = new Script().frame(1_000, true, 0x65);
        broken.blockModelProblem = "avc.hw cannot use the block model (IllegalStateException no block model)";
        factory.then(broken);
        start(VideoCodec.H264);

        expectSession(1);
        expect(MediaKind.FRAME);
        assertTrue(factory.awaitOpened().blockModelRequested());
        assertTrue(listener.nextNotice().contains("cannot use the block model"));
    }

    @Test
    void r11TheBlockModelIsTriedAgainOnceTheGeometryChanges() throws Exception {
        final Script broken = new Script().frame(1_000, true, 0x65);
        broken.blockModelProblem = "avc.hw cannot use the block model (IllegalStateException no block model)";
        final Script fine = new Script().frame(2_000, true, 0x65);
        factory.then(broken).then(fine);
        start(VideoCodec.H264);

        expectSession(1);
        expect(MediaKind.FRAME);
        assertTrue(listener.nextNotice().contains("cannot use the block model"));
        streamer.displayChanged(displays.current.get());
        displays.current.set(FakeEncoding.display(2400, 1080, 1, true));
        streamer.displayChanged(displays.current.get());

        expectSession(2);
        assertTrue(factory.awaitOpened().blockModelRequested(),
                "a new picture size must try the block model again instead of remembering the failure");
    }

    @Test
    void r11TheBlockModelIsNotTriedAgainUntilTheGeometryOrSettingsChange() throws Exception {
        final Script broken = new Script().frame(1_000, true, 0x65);
        broken.blockModelProblem = "avc.hw cannot use the block model (IllegalStateException no block model)";
        final Script again = new Script().frame(2_000, true, 0x65);
        again.blockModelProblem = broken.blockModelProblem;
        factory.then(broken).then(again);
        start(VideoCodec.H264);

        expectSession(1);
        expect(MediaKind.FRAME);
        assertTrue(factory.awaitOpened().blockModelRequested());
        assertTrue(listener.nextNotice().contains("cannot use the block model"));

        streamer.updateSettings(settings(VideoCodec.H264));
        expectSession(2);
        final FakeEncoding.Session second = factory.awaitOpened();
        expect(MediaKind.FRAME);
        assertFalse(second.blockModelRequested(),
                "the same encoder and picture size does not retry a block model that just failed");
    }

    @Test
    void r11SkippedFramesAreReportedWhenTheSessionEnds() throws Exception {
        final Script script = new Script().frame(1_000, true, 0x65);
        script.skipped = 7;
        factory.then(script);
        start(VideoCodec.H264);

        expectSession(1);
        expect(MediaKind.FRAME);
        final FakeEncoding.Session session = factory.awaitOpened();
        session.queue.add(FakeEncoding.frame(2_000, false, 0x41));
        expect(MediaKind.FRAME);
        streamer.stop();
        awaitEnd();
        assertTrue(listener.nextNotice().contains("skipped 7 source frames"));
    }

    @Test
    void r12RestartVideoReopensTheEncoderWithoutChangingTheSessionOrTheSettings() throws Exception {
        factory.then(new Script().frame(1_000, true, 0x65)).then(new Script().frame(2_000, true, 0x65));
        start(VideoCodec.H264);

        expectSession(1);
        expect(MediaKind.FRAME);
        final FakeEncoding.Session first = factory.awaitOpened();
        assertEquals(settings(VideoCodec.H264), first.settings);

        streamer.restart("reason 1");

        expectSession(2);
        final Media.Packet restarted = expect(MediaKind.FRAME);
        assertTrue(restarted.header.keyFrame, "the first frame of the rebuilt encoder must be a key frame");
        assertTrue(first.closed);
        final FakeEncoding.Session second = factory.awaitOpened();
        assertEquals("avc.hw", second.attempt.encoder());
        assertEquals(new VideoSettings(0, VideoCodec.H264, 0, 0, 8_000_000, 0), second.settings,
                "a rebuild keeps the settings it had; only the encoder is created again");
        assertFalse(second.closed);
    }

    @Test
    void r12ANamedEncoderIsTheOnlyOneTheLadderTries() throws Exception {
        factory.then(new Script().frame(1_000, true, 0x65));
        start(new VideoSettings(0, VideoCodec.H264, 0, 0, 8_000_000, 0, VideoPriority.BALANCED, "avc.sw", 0, 0, 0, 0),
                FakeEncoding.ENCODERS, false);

        expectSession(1);
        expect(MediaKind.FRAME);
        assertEquals("avc.sw", factory.attempts.get(0).encoder());
        assertEquals(1, factory.attempts.size());
    }

    @Test
    void r12ANamedEncoderThePhoneDoesNotHaveIsReportedInsteadOfQuietlyChoosingAnother() throws Exception {
        factory.then(new Script().frame(1_000, true, 0x65));
        start(new VideoSettings(0, VideoCodec.H264, 0, 0, 8_000_000, 0, VideoPriority.BALANCED, "avc.missing", 0, 0,
                0, 0), FakeEncoding.ENCODERS, false);

        final String notice = listener.nextNotice();
        assertTrue(notice.startsWith("error notFound: "), notice);
        assertTrue(notice.contains("the encoder the video settings name is not on this phone"), notice);
        assertTrue(notice.contains("avc.missing"), notice);
        assertTrue(factory.attempts.isEmpty(), "no other encoder is tried when one is named");
        awaitEnd();
    }

    @Test
    void r12TheCropBecomesThePictureSizeAndReachesTheSessionDescription() throws Exception {
        factory.then(new Script().config().frame(1_000, true, 0x65));
        final VideoSettings cropped = new VideoSettings(0, VideoCodec.H264, 0, 0, 8_000_000, 0,
                VideoPriority.BALANCED, "", 0, 240, 1080, 1440);
        start(cropped, FakeEncoding.ENCODERS, false);

        final VideoSessionInfo info = expectSession(1);
        assertEquals(1080, info.cropWidth);
        assertEquals(1440, info.cropHeight);
        assertEquals(240, info.cropY);
        assertEquals(2400, info.displayHeight, "the session still says how big the display is");
        assertEquals(new PictureCrop(0, 240, 1080, 1440), factory.pictures.get(0));
        expect(MediaKind.CONFIG);
        expect(MediaKind.FRAME);
    }

    @Test
    void r12TheEncoderIsAskedForTheCroppedPictureSizeNotTheDisplaySize() throws Exception {
        factory.then(new Script().frame(1_000, true, 0x65));
        final VideoSettings cropped = new VideoSettings(0, VideoCodec.H264, 0, 0, 8_000_000, 0,
                VideoPriority.BALANCED, "", 0, 240, 1080, 1440);
        start(cropped, FakeEncoding.ENCODERS, false);

        expectSession(1);
        assertEquals(1080, factory.attempts.get(0).size().width());
        assertEquals(1440, factory.attempts.get(0).size().height());
    }

    @Test
    void r12ACropThatDoesNotFitTheDisplayIsReportedAndNothingStreams() throws Exception {
        factory.then(new Script().frame(1_000, true, 0x65));
        final VideoSettings over = new VideoSettings(0, VideoCodec.H264, 0, 0, 8_000_000, 0,
                VideoPriority.BALANCED, "", 900, 0, 1080, 2400);
        start(over, FakeEncoding.ENCODERS, false);

        final String notice = listener.nextNotice();
        assertTrue(notice.startsWith("error invalidParameter: "), notice);
        assertTrue(notice.contains("does not fit the 1080x2400 display"), notice);
        assertTrue(factory.attempts.isEmpty(), "a crop that does not fit starts no encoder");
        awaitEnd();
    }
}
