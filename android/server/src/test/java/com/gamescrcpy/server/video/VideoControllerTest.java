package com.gamescrcpy.server.video;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertInstanceOf;
import static org.junit.jupiter.api.Assertions.assertNull;
import static org.junit.jupiter.api.Assertions.assertTrue;

import com.gamescrcpy.protocol.Codec;
import com.gamescrcpy.protocol.Constants;
import com.gamescrcpy.protocol.Direction;
import com.gamescrcpy.protocol.Enums.ErrorCode;
import com.gamescrcpy.protocol.Enums.MediaKind;
import com.gamescrcpy.protocol.Enums.NoticeLevel;
import com.gamescrcpy.protocol.Enums.VideoCodec;
import com.gamescrcpy.protocol.Enums.VideoPriority;
import com.gamescrcpy.protocol.Enums.VideoSource;
import com.gamescrcpy.protocol.FrameContext;
import com.gamescrcpy.protocol.Media;
import com.gamescrcpy.protocol.MediaChannel;
import com.gamescrcpy.protocol.Message;
import com.gamescrcpy.protocol.Messages.ConfigureVideo;
import com.gamescrcpy.protocol.Messages.Notice;
import com.gamescrcpy.protocol.Messages.ReceiverReport;
import com.gamescrcpy.protocol.Messages.VideoSessionInfo;
import com.gamescrcpy.server.MediaClock;
import com.gamescrcpy.server.device.DisplaySnapshot;
import com.gamescrcpy.server.transport.Connection;
import com.gamescrcpy.server.transport.StreamEndpoint;
import com.gamescrcpy.server.video.FakeEncoding.Script;
import com.gamescrcpy.server.wrappers.PlatformException;
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.ByteBuffer;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicLong;
import java.util.function.LongSupplier;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.Test;

class VideoControllerTest {

    private static final class Pipe implements Connection {
        final ByteArrayOutputStream messages = new ByteArrayOutputStream();
        final BlockingQueue<byte[]> packets = new LinkedBlockingQueue<>();
        final CountDownLatch closed = new CountDownLatch(1);

        @Override
        public InputStream input() {
            return new ByteArrayInputStream(new byte[0]);
        }

        @Override
        public OutputStream output() {
            return messages;
        }

        @Override
        public void setReadTimeout(int milliseconds) {
        }

        @Override
        public void writePacket(byte[] header, ByteBuffer payload) throws IOException {
            if (closed.getCount() == 0) {
                throw new IOException("closed");
            }
            final byte[] packet = new byte[header.length + payload.remaining()];
            System.arraycopy(header, 0, packet, 0, header.length);
            payload.get(packet, header.length, packet.length - header.length);
            packets.add(packet);
        }

        @Override
        public void close() {
            closed.countDown();
        }

        Media.Packet nextPacket() throws InterruptedException {
            final byte[] packet = packets.poll(FakeEncoding.WAIT_SECONDS, TimeUnit.SECONDS);
            if (packet == null) {
                throw new AssertionError("no packet arrived");
            }
            return Media.decodePacket(MediaChannel.VIDEO, packet, 0, packet.length);
        }

        List<Message> messages() {
            final byte[] bytes = messages.toByteArray();
            final List<Message> result = new ArrayList<>();
            for (int offset = 0; offset < bytes.length; ) {
                final Codec.FrameHeader header = Codec.decodeFrameHeader(FrameContext.CONTROL, Direction.TO_CLIENT,
                        bytes, offset, Constants.FRAME_HEADER_SIZE);
                offset += Constants.FRAME_HEADER_SIZE;
                result.add(Codec.decodePayload(header.type.create(), bytes, offset, header.length));
                offset += header.length;
            }
            return result;
        }
    }

    private final FakeEncoding.Factory factory = new FakeEncoding.Factory();
    private final FakeEncoding.Displays displays = new FakeEncoding.Displays();

    private VideoController controller(List<com.gamescrcpy.server.device.EncoderCatalog.Encoder> encoders) {
        return controller(encoders, MediaClock::nowUs);
    }

    private VideoController controller(List<com.gamescrcpy.server.device.EncoderCatalog.Encoder> encoders,
                                       LongSupplier clock) {
        return controller(encoders, clock, (e, w, h) -> true);
    }

    private VideoController controller(List<com.gamescrcpy.server.device.EncoderCatalog.Encoder> encoders,
                                       LongSupplier clock, EncoderLadder.SizeSupport sizes) {
        return new VideoController(factory, () -> encoders, sizes, displays, () -> {
        }, TimeUnit.SECONDS.toNanos(1), clock);
    }

    private final VideoController video = controller(FakeEncoding.ENCODERS);

    private static ConfigureVideo configure(VideoSource source) {
        final ConfigureVideo message = new ConfigureVideo();
        message.source = source;
        message.codec = VideoCodec.H264;
        message.bitrate = 4_000_000;
        return message;
    }

    @AfterEach
    void tearDown() {
        video.connectionLost();
    }

    @Test
    void streamsOnceConfigurationAndChannelBothExist() throws Exception {
        factory.then(new Script().frame(1, true, 0x65));
        video.configure(configure(VideoSource.DISPLAY));
        assertTrue(factory.attempts.isEmpty(), "streaming started without a channel");

        final Pipe pipe = new Pipe();
        video.videoChannelOpened(new StreamEndpoint(pipe));
        assertEquals(MediaKind.SESSION, pipe.nextPacket().header.kind);
        assertEquals(MediaKind.FRAME, pipe.nextPacket().header.kind);
        assertEquals(1, video.sessionNumber());
        assertEquals(4_000_000, factory.awaitOpened().settings.bitrate());
    }

    @Test
    void channelFirstThenConfiguration() throws Exception {
        final Pipe pipe = new Pipe();
        video.videoChannelOpened(new StreamEndpoint(pipe));
        assertTrue(factory.attempts.isEmpty(), "streaming started without a configuration");
        video.configure(configure(VideoSource.DISPLAY));
        assertEquals(MediaKind.SESSION, pipe.nextPacket().header.kind);
    }

    @Test
    void newChannelReleasesTheOldEncoderBeforeOpeningAnother() throws Exception {
        factory.then(new Script().frame(1, true, 0x65)).then(new Script().frame(2, true, 0x65));
        video.configure(configure(VideoSource.DISPLAY));
        final Pipe first = new Pipe();
        video.videoChannelOpened(new StreamEndpoint(first));
        first.nextPacket();

        final Pipe second = new Pipe();
        video.videoChannelOpened(new StreamEndpoint(second));
        assertEquals(2, second.nextPacket().header.session);
        assertEquals(List.of("open 1", "close 1", "open 2"), List.copyOf(factory.events).subList(0, 3));
    }

    @Test
    void lostConnectionStopsAndResumptionStreamsAgain() throws Exception {
        factory.then(new Script().frame(1, true, 0x65)).then(new Script().frame(2, true, 0x65));
        video.configure(configure(VideoSource.DISPLAY));
        final Pipe before = new Pipe();
        video.videoChannelOpened(new StreamEndpoint(before));
        before.nextPacket();

        video.connectionLost();
        assertTrue(factory.events.contains("close 1"), "the encoder outlived the connection");
        assertEquals(0, video.sessionNumber());

        final Pipe resumed = new Pipe();
        video.videoChannelOpened(new StreamEndpoint(resumed));
        assertEquals(2, resumed.nextPacket().header.session);
    }

    @Test
    void repeatedSettingsKeepTheRunningSessionAndChangedOnesRestartIt() throws Exception {
        factory.then(new Script().frame(1, true, 0x65)).then(new Script().frame(2, true, 0x65));
        video.configure(configure(VideoSource.DISPLAY));
        final Pipe pipe = new Pipe();
        video.videoChannelOpened(new StreamEndpoint(pipe));
        pipe.nextPacket();
        pipe.nextPacket();
        assertEquals(4_000_000, factory.awaitOpened().settings.bitrate());

        video.configure(configure(VideoSource.DISPLAY));
        assertNull(pipe.packets.poll(300, TimeUnit.MILLISECONDS), "identical settings rebuilt the encoder");
        assertEquals(1, video.sessionNumber());

        final ConfigureVideo changed = configure(VideoSource.DISPLAY);
        changed.bitrate = 2_000_000;
        video.configure(changed);
        assertEquals(2, pipe.nextPacket().header.session);
        assertEquals(MediaKind.FRAME, pipe.nextPacket().header.kind);
        assertEquals(2_000_000, factory.awaitOpened().settings.bitrate());
    }

    @Test
    void r10ThePicturePriorityReachesTheEncoderAndOnlyCrossingQualityRebuildsIt() throws Exception {
        factory.then(new Script().frame(1, true, 0x65)).then(new Script().frame(2, true, 0x65))
                .then(new Script().frame(3, true, 0x65));
        video.configure(configure(VideoSource.DISPLAY));
        final Pipe pipe = new Pipe();
        video.videoChannelOpened(new StreamEndpoint(pipe));
        assertEquals(1, pipe.nextPacket().header.session);
        assertEquals(MediaKind.FRAME, pipe.nextPacket().header.kind);
        assertEquals(VideoPriority.BALANCED, factory.awaitOpened().settings.priority());

        video.setPriority(VideoPriority.LATENCY);
        assertNull(pipe.packets.poll(300, TimeUnit.MILLISECONDS), "a latency-only change rebuilt the encoder");
        assertEquals(1, video.sessionNumber());

        video.setPriority(VideoPriority.QUALITY);
        assertEquals(2, pipe.nextPacket().header.session);
        assertEquals(MediaKind.FRAME, pipe.nextPacket().header.kind);
        assertEquals(VideoPriority.QUALITY, factory.awaitOpened().settings.priority());

        video.setPriority(VideoPriority.BALANCED);
        assertEquals(3, pipe.nextPacket().header.session);
        assertEquals(MediaKind.FRAME, pipe.nextPacket().header.kind);
        assertEquals(VideoPriority.BALANCED, factory.awaitOpened().settings.priority());

        video.setPriority(VideoPriority.LATENCY);
        assertNull(pipe.packets.poll(300, TimeUnit.MILLISECONDS), "a latency-only change rebuilt the encoder");
        assertEquals(3, video.sessionNumber());
    }

    private static ReceiverReport report(long delayMinUs, long delayMeanUs, long bytes) {
        final ReceiverReport report = new ReceiverReport();
        report.videoSession = 1;
        report.intervalUs = 200_000;
        report.frames = 12;
        report.bytes = bytes;
        report.delayMinUs = delayMinUs;
        report.delayMeanUs = delayMeanUs;
        report.delayMaxUs = delayMeanUs;
        return report;
    }

    @Test
    void receiverReportsLowerTheBitRateWithinTheClientsCap() throws Exception {
        factory.then(new Script().frame(1, true, 0x65));
        video.configure(configure(VideoSource.DISPLAY));
        final Pipe pipe = new Pipe();
        video.videoChannelOpened(new StreamEndpoint(pipe));
        pipe.nextPacket();
        pipe.nextPacket();
        final FakeEncoding.Session session = factory.awaitOpened();

        video.receiverReport(report(50_000, 51_000, 100_000));
        video.receiverReport(report(50_000, 160_000, 50_000));
        assertTrue(session.calls.contains("bitrate 3400000"), session.calls.toString());

        video.setBitrate(1_000_000);
        assertTrue(session.calls.contains("bitrate 1000000"), session.calls.toString());
    }

    @Test
    void r11AnEncoderThatRefusesABitRateChangeIsReportedAndEveryLaterChangeIsTried() throws Exception {
        factory.then(new Script().frame(1, true, 0x65));
        video.configure(configure(VideoSource.DISPLAY));
        final Pipe control = new Pipe();
        video.controlConnected(new StreamEndpoint(control));
        final Pipe pipe = new Pipe();
        video.videoChannelOpened(new StreamEndpoint(pipe));
        pipe.nextPacket();
        pipe.nextPacket();
        final FakeEncoding.Session session = factory.awaitOpened();
        session.refusesBitrate = true;

        video.setBitrate(2_000_000);
        assertTrue(bitratesOf(session).contains("bitrate 2000000"), session.calls.toString());
        final Notice refused = assertInstanceOf(Notice.class, control.messages().get(0));
        assertEquals(NoticeLevel.WARNING, refused.level);
        assertEquals(ErrorCode.ENCODER_FAILURE, refused.code);
        assertTrue(refused.message.contains("2000 kbit/s"), refused.message);

        video.setBitrate(1_500_000);
        assertTrue(bitratesOf(session).contains("bitrate 1500000"),
                "a later change must reach the encoder again: " + session.calls);
        video.setBitrate(1_000_000);
        assertTrue(bitratesOf(session).contains("bitrate 1000000"), session.calls.toString());
        assertEquals(1, control.messages().stream().filter(Notice.class::isInstance).count(),
                "the same refusal is reported once, not on every change");
    }

    @Test
    void r11TheRateControlKeepsFollowingTheLinkAfterTheEncoderRefusesAChange() throws Exception {
        final AtomicLong now = new AtomicLong(1_000_000);
        final VideoController stepping = controller(FakeEncoding.ENCODERS, now::get);
        factory.then(new Script().frame(1, true, 0x65));
        final Pipe control = new Pipe();
        stepping.controlConnected(new StreamEndpoint(control));
        stepping.configure(configure(VideoSource.DISPLAY));
        final Pipe pipe = new Pipe();
        stepping.videoChannelOpened(new StreamEndpoint(pipe));
        pipe.nextPacket();
        pipe.nextPacket();
        final FakeEncoding.Session session = factory.awaitOpened();
        session.refusesBitrate = true;

        for (int i = 0; i < 3; ++i) {
            now.addAndGet(2_000_000);
            stepping.receiverReport(report(50_000, 500_000, 0));
        }
        assertTrue(bitratesOf(session).size() > 1,
                "the rate control must follow the link instead of freezing when the encoder refuses: "
                        + session.calls);
        assertEquals(1, control.messages().stream().filter(Notice.class::isInstance).map(Notice.class::cast)
                .filter(notice -> notice.code == ErrorCode.ENCODER_FAILURE).count(),
                "the same refusal is reported once while the rate keeps being sent");
        stepping.connectionLost();
    }

    private static List<String> bitratesOf(FakeEncoding.Session session) {
        synchronized (session.calls) {
            return session.calls.stream().filter(call -> call.startsWith("bitrate")).toList();
        }
    }

    @Test
    void anEncoderTheLinkCannotCarryAtItsFloorStreamsSmallerWithANotice() throws Exception {
        final AtomicLong now = new AtomicLong(1_000_000);
        final VideoController stepping = controller(FakeEncoding.ENCODERS, now::get, (e, w, h) -> Math.max(w, h) <= 1920);
        final Script heavy = new Script().frame(1, true, 0x65, 25_000);
        for (int pts = 2; pts <= 40; ++pts) {
            heavy.frame(pts, false, 0x41, 25_000);
        }
        factory.then(heavy).then(new Script().frame(100, true, 0x65));
        final Pipe control = new Pipe();
        stepping.controlConnected(new StreamEndpoint(control));
        stepping.configure(configure(VideoSource.DISPLAY));
        final Pipe pipe = new Pipe();
        stepping.videoChannelOpened(new StreamEndpoint(pipe));
        for (int packet = 0; packet < 41; ++packet) {
            pipe.nextPacket();
        }
        assertEquals(0, factory.awaitOpened().settings.maxSize());

        stepping.receiverReport(report(50_000, 51_000, 5_000));
        for (int i = 0; i < 15; ++i) {
            now.addAndGet(200_000);
            stepping.receiverReport(report(50_000, 400_000, 5_000));
        }
        assertEquals(1440, factory.awaitOpened().settings.maxSize());
        final Notice notice = assertInstanceOf(Notice.class, control.messages().get(0));
        assertEquals(NoticeLevel.WARNING, notice.level);
        assertEquals(ErrorCode.VIDEO_REDUCED, notice.code);

        final Pipe resumed = new Pipe();
        stepping.controlConnected(new StreamEndpoint(resumed));
        assertEquals(ErrorCode.VIDEO_REDUCED, ((Notice) resumed.messages().get(0)).code);
        final ConfigureVideo changed = configure(VideoSource.DISPLAY);
        changed.bitrate = 2_000_000;
        stepping.configure(changed);
        assertEquals(ErrorCode.VIDEO_RESTORED, ((Notice) resumed.messages().get(1)).code);
        assertEquals(0, factory.awaitOpened().settings.maxSize());
        stepping.connectionLost();
    }

    @Test
    void virtualDisplayIsRefusedWithANotice() throws Exception {
        final Pipe control = new Pipe();
        video.controlConnected(new StreamEndpoint(control));
        video.configure(configure(VideoSource.VIRTUAL_DISPLAY));

        final Notice notice = assertInstanceOf(Notice.class, control.messages().get(0));
        assertEquals(NoticeLevel.ERROR, notice.level);
        assertEquals(ErrorCode.CHANNEL_UNAVAILABLE, notice.code);
        assertTrue(factory.attempts.isEmpty());
    }

    @Test
    void r12ADisplayThatIsNotOnThePhoneIsRefusedAndNothingStreams() throws Exception {
        final VideoController apps = withScreens(snapshot(0, 1080, 2400, 0, 420));
        final Pipe control = new Pipe();
        apps.controlConnected(new StreamEndpoint(control));
        final ConfigureVideo missing = configure(VideoSource.DISPLAY);
        missing.displayId = 5;
        apps.configure(missing);

        final Notice notice = assertInstanceOf(Notice.class, control.messages().get(0));
        assertEquals(NoticeLevel.ERROR, notice.level);
        assertEquals(ErrorCode.NOT_FOUND, notice.code);
        assertEquals(VideoController.NO_DISPLAY, apps.videoDisplay(), "the missing display was not kept");
        apps.close();
    }

    @Test
    void r12ACropThatDoesNotFitTheDisplayIsRefusedWithoutClamping() throws Exception {
        final VideoController apps = withScreens(snapshot(0, 1080, 2400, 0, 420));
        final Pipe control = new Pipe();
        apps.controlConnected(new StreamEndpoint(control));
        final ConfigureVideo over = configure(VideoSource.DISPLAY);
        over.cropX = 100;
        over.cropY = 0;
        over.cropWidth = 1000;
        over.cropHeight = 2400;
        apps.configure(over);

        final Notice notice = assertInstanceOf(Notice.class, control.messages().get(0));
        assertEquals(NoticeLevel.ERROR, notice.level);
        assertEquals(ErrorCode.INVALID_PARAMETER, notice.code);
        assertEquals(VideoController.NO_DISPLAY, apps.videoDisplay());
        apps.close();
    }

    @Test
    void r12ACropThatFitsTheDisplayReachesTheEncoderAndTheSession() throws Exception {
        final VideoController apps = withScreens(snapshot(0, 1080, 2400, 0, 420));
        final Pipe control = new Pipe();
        apps.controlConnected(new StreamEndpoint(control));
        factory.then(new Script().frame(1, true, 0x65));
        final ConfigureVideo box = configure(VideoSource.DISPLAY);
        box.cropX = 0;
        box.cropY = 240;
        box.cropWidth = 1080;
        box.cropHeight = 1440;
        apps.configure(box);
        final Pipe pipe = new Pipe();
        apps.videoChannelOpened(new StreamEndpoint(pipe));

        final VideoSessionInfo info = assertInstanceOf(VideoSessionInfo.class, pipe.nextPacket().session);
        assertEquals(240, info.cropY);
        assertEquals(1080, info.cropWidth);
        assertEquals(1440, info.cropHeight);
        assertEquals(2400, info.displayHeight);
        assertEquals(1, pipe.nextPacket().header.session);
        assertEquals(new PictureCrop(0, 240, 1080, 1440), factory.pictures.get(0));
        assertTrue(control.messages().isEmpty(), "a crop that fits was refused");
        apps.close();
    }

    @Test
    void r12ADisplayOtherThanTheMainOneIsRefusedBelowAndroid10BecauseInputCannotReachIt() throws Exception {
        final VideoController apps = new VideoController(factory, () -> FakeEncoding.ENCODERS, (e, w, h) -> true,
                displayId -> snapshot(displayId, 1080, 2400, 0, 420), null, () -> {
                }, TimeUnit.SECONDS.toNanos(1), MediaClock::nowUs, () -> 28);
        final Pipe control = new Pipe();
        apps.controlConnected(new StreamEndpoint(control));
        final ConfigureVideo second = configure(VideoSource.DISPLAY);
        second.displayId = 1;
        apps.configure(second);

        final Notice notice = assertInstanceOf(Notice.class, control.messages().get(0));
        assertEquals(ErrorCode.UNSUPPORTED_ANDROID, notice.code);
        assertEquals(VideoController.NO_DISPLAY, apps.videoDisplay());
        apps.close();
    }

    @Test
    void r12ASidewaysDisplayUsesTheCropTunedToTheCurrentDirection() throws Exception {
        final VideoController turned = new VideoController(factory, () -> FakeEncoding.ENCODERS, (e, w, h) -> true,
                displayId -> snapshot(displayId, 2400, 1080, 1, 420), null, () -> {
                }, TimeUnit.SECONDS.toNanos(1), MediaClock::nowUs, () -> 34);
        factory.then(new Script().frame(1, true, 0x65));
        final ConfigureVideo box = configure(VideoSource.DISPLAY);
        box.cropX = 120;
        box.cropY = 240;
        box.cropWidth = 800;
        box.cropHeight = 1200;
        turned.configure(box);
        final Pipe pipe = new Pipe();
        turned.videoChannelOpened(new StreamEndpoint(pipe));

        final VideoSessionInfo info = assertInstanceOf(VideoSessionInfo.class, pipe.nextPacket().session);
        assertEquals(1, info.rotation);
        assertEquals(240, info.cropX);
        assertEquals(120, info.cropY);
        assertEquals(1200, info.cropWidth);
        assertEquals(800, info.cropHeight);
        assertEquals(2400, info.displayWidth, "the session keeps saying how big the display is");
        assertEquals(1080, info.displayHeight);
        turned.close();
    }

    private static final class Screens implements IndependentDisplays {
        final List<String> calls = java.util.Collections.synchronizedList(new ArrayList<>());
        final java.util.Map<Integer, DisplaySnapshot> shown = new java.util.concurrent.ConcurrentHashMap<>();
        int nextId = 7;
        volatile boolean refusesResize;

        @Override
        public synchronized int create(int width, int height, int densityDpi) {
            final int displayId = nextId++;
            calls.add("create " + displayId + " " + width + "x" + height + " " + densityDpi);
            shown.put(displayId, snapshot(displayId, width, height, 0, densityDpi));
            return displayId;
        }

        @Override
        public void resize(int displayId, int width, int height, int densityDpi) throws PlatformException {
            if (refusesResize) {
                throw new PlatformException("the system refused the " + width + "x" + height + " size");
            }
            calls.add("resize " + displayId + " " + width + "x" + height + " " + densityDpi);
            shown.put(displayId, snapshot(displayId, width, height, 0, densityDpi));
        }

        @Override
        public void release(int displayId) {
            calls.add("release " + displayId);
            shown.remove(displayId);
        }
    }

    private static DisplaySnapshot snapshot(int displayId, int width, int height, int rotation, int densityDpi) {
        return new DisplaySnapshot(displayId, width, height, rotation, displayId, 0, densityDpi, 60_000,
                DisplaySnapshot.STATE_ON, 0, 0, 0, 0);
    }

    private final Screens screens = new Screens();

    private VideoController withScreens(DisplaySnapshot main) {
        return new VideoController(factory, () -> FakeEncoding.ENCODERS, (e, w, h) -> true,
                displayId -> displayId == 0 ? main : screens.shown.get(displayId), screens, () -> {
                }, TimeUnit.SECONDS.toNanos(1), MediaClock::nowUs, () -> 34);
    }

    private static ConfigureVideo independent(int width, int height, int densityDpi) {
        final ConfigureVideo message = configure(VideoSource.VIRTUAL_DISPLAY);
        message.virtualWidth = width;
        message.virtualHeight = height;
        message.virtualDensity = densityDpi;
        return message;
    }

    @Test
    void anIndependentDisplayTakesTheMainDisplaysNaturalSizeAndStreamsFromIt() throws Exception {
        final VideoController apps = withScreens(snapshot(0, 2400, 1080, 1, 420));
        assertTrue(apps.supportsIndependentDisplays());
        factory.then(new Script().frame(1, true, 0x65));
        apps.configure(independent(0, 0, 0));
        assertEquals(List.of("create 7 1080x2400 420"), List.copyOf(screens.calls));
        assertEquals(7, apps.videoDisplay());
        assertTrue(apps.showsIndependent(7));

        final Pipe pipe = new Pipe();
        apps.videoChannelOpened(new StreamEndpoint(pipe));
        final Media.Packet session = pipe.nextPacket();
        assertEquals(MediaKind.SESSION, session.header.kind);
        assertEquals(7, assertInstanceOf(VideoSessionInfo.class, session.session).displayId);
        assertEquals(7, factory.awaitOpened().settings.displayId());
        apps.close();
        assertEquals("release 7", screens.calls.get(screens.calls.size() - 1));
    }

    @Test
    void theSameRequestKeepsTheDisplayAndAnotherSizeReplacesIt() throws Exception {
        final VideoController apps = withScreens(snapshot(0, 1080, 2400, 0, 440));
        apps.configure(independent(0, 0, 0));
        apps.configure(independent(0, 0, 0));
        assertEquals(List.of("create 7 1080x2400 440"), List.copyOf(screens.calls));

        apps.configure(independent(1920, 1080, 320));
        assertEquals(List.of("create 7 1080x2400 440", "create 8 1920x1080 320", "release 7"),
                List.copyOf(screens.calls));
        assertEquals(8, apps.videoDisplay());

        apps.configure(configure(VideoSource.DISPLAY));
        assertEquals("release 8", screens.calls.get(screens.calls.size() - 1));
        assertEquals(0, apps.videoDisplay());
        apps.close();
        assertEquals(4, screens.calls.size());
    }

    @Test
    void contentTurnedSidewaysSwapsTheDisplaySizeInsteadOfStreamingItSideways() throws Exception {
        final VideoController apps = withScreens(snapshot(0, 1080, 2400, 0, 420));
        factory.then(new Script().frame(1, true, 0x65)).then(new Script().frame(2, true, 0x65));
        apps.configure(independent(0, 0, 0));
        final Pipe pipe = new Pipe();
        apps.videoChannelOpened(new StreamEndpoint(pipe));
        assertEquals(1, pipe.nextPacket().header.session);
        pipe.nextPacket();

        apps.displayChanged(snapshot(7, 2400, 1080, 1, 420));
        assertEquals("resize 7 2400x1080 420", screens.calls.get(screens.calls.size() - 1));
        assertNull(pipe.packets.poll(300, TimeUnit.MILLISECONDS), "the sideways picture was streamed");

        final DisplaySnapshot upright = snapshot(7, 2400, 1080, 0, 420);
        screens.shown.put(7, upright);
        apps.displayChanged(upright);
        final Media.Packet turned = pipe.nextPacket();
        assertEquals(2, turned.header.session);
        assertEquals(2400, assertInstanceOf(VideoSessionInfo.class, turned.session).displayWidth);
        apps.close();
    }

    @Test
    void r10AnIndependentDisplayKeepsFollowingEveryTurn() {
        final VideoController apps = withScreens(snapshot(0, 1080, 2400, 0, 420));
        apps.configure(independent(0, 0, 0));
        apps.displayChanged(snapshot(7, 2400, 1080, 1, 420));
        apps.displayChanged(snapshot(7, 1080, 2400, 3, 420));
        apps.displayChanged(snapshot(7, 2400, 1080, 1, 420));
        apps.displayChanged(snapshot(7, 1080, 2400, 3, 420));
        apps.displayChanged(snapshot(7, 2400, 1080, 1, 420));
        assertEquals(List.of("resize 7 2400x1080 420", "resize 7 1080x2400 420", "resize 7 2400x1080 420",
                "resize 7 1080x2400 420", "resize 7 2400x1080 420"),
                List.copyOf(screens.calls.subList(1, screens.calls.size())));
        apps.close();
    }

    @Test
    void r10ADisplayThatAlreadyHasTheSnapshotsSizeIsNotResizedAgain() {
        final VideoController apps = withScreens(snapshot(0, 1080, 2400, 0, 420));
        apps.configure(independent(0, 0, 0));
        apps.displayChanged(snapshot(7, 2400, 1080, 1, 420));
        apps.displayChanged(snapshot(7, 2400, 1080, 1, 420));
        apps.displayChanged(snapshot(7, 2400, 1080, 1, 420));
        assertEquals(1, screens.calls.stream().filter(call -> call.startsWith("resize")).count());
        apps.close();
    }

    @Test
    void anIndependentDisplayIsMadeAtTheSizeItsVideoIsSentAtWithItsDensityScaled() {
        final VideoController apps = withScreens(snapshot(0, 1220, 2712, 0, 480));
        final ConfigureVideo limited = independent(0, 0, 0);
        limited.maxSize = 1600;
        apps.configure(limited);
        assertEquals(List.of("create 7 720x1600 283"), List.copyOf(screens.calls));
        apps.close();
    }

    @Test
    void anAskedSizeWithoutADensityKeepsTheLayoutItHasOnThePhone() {
        final VideoController apps = withScreens(snapshot(0, 1080, 2400, 0, 420));
        apps.configure(independent(720, 1600, 0));
        assertEquals(List.of("create 7 720x1600 280"), List.copyOf(screens.calls));
        apps.close();
    }

    @Test
    void aLowerMaxSizeResizesTheIndependentDisplayAndAHigherOneGivesItsSizeBack() {
        final VideoController apps = withScreens(snapshot(0, 1080, 2400, 0, 420));
        apps.configure(independent(0, 0, 0));
        final ConfigureVideo limited = independent(0, 0, 0);
        limited.maxSize = 1200;
        apps.configure(limited);
        apps.configure(independent(0, 0, 0));
        assertEquals(List.of("create 7 1080x2400 420", "resize 7 544x1200 210", "resize 7 1080x2400 420"),
                List.copyOf(screens.calls));
        apps.close();
    }

    @Test
    void theIndependentDisplaySizeIsAlignedForTheEncoder() {
        assertEquals(new VideoController.IndependentSize(1224, 2712, 480),
                VideoController.independentSize(1220, 2712, 480, 0));
        assertEquals(new VideoController.IndependentSize(864, 1920, 340),
                VideoController.independentSize(1220, 2712, 480, 1920));
    }

    @Test
    void r11AnIndependentDisplayFollowsTheSizeTheEncoderActuallyMakes() throws Exception {
        final VideoController apps = withScreens(snapshot(0, 1080, 2400, 0, 420));
        apps.configure(independent(0, 0, 0));
        assertEquals(List.of("create 7 1080x2400 420"), List.copyOf(screens.calls));
        factory.fail("the display size is refused").then(new Script().frame(1, true, 0x65));
        final Pipe pipe = new Pipe();
        apps.videoChannelOpened(new StreamEndpoint(pipe));
        final VideoSessionInfo info = assertInstanceOf(VideoSessionInfo.class, pipe.nextPacket().session);
        assertEquals("864x1920", info.frameWidth + "x" + info.frameHeight);
        assertEquals(MediaKind.FRAME, pipe.nextPacket().header.kind);
        assertEquals("resize 7 864x1920 420", screens.calls.get(screens.calls.size() - 1),
                "the display follows the picture size the encoder made");
        apps.close();
    }

    @Test
    void r11ARefusedResizeKeepsTheRecordedDisplaySize() {
        final VideoController apps = withScreens(snapshot(0, 1080, 2400, 0, 420));
        apps.configure(independent(0, 0, 0));
        assertEquals(List.of("create 7 1080x2400 420"), List.copyOf(screens.calls));
        screens.refusesResize = true;
        final ConfigureVideo limited = independent(0, 0, 0);
        limited.maxSize = 1200;
        apps.configure(limited);
        assertEquals(List.of("create 7 1080x2400 420"), List.copyOf(screens.calls),
                "a refused resize is not recorded as done");
        apps.close();
    }

    @Test
    void exhaustedLadderClosesTheVideoChannel() throws Exception {
        final VideoController single = controller(List.of(FakeEncoding.AVC_HW));
        factory.fail("one").fail("two").fail("three");
        final Pipe control = new Pipe();
        single.controlConnected(new StreamEndpoint(control));
        single.configure(configure(VideoSource.DISPLAY));
        final Pipe pipe = new Pipe();
        single.videoChannelOpened(new StreamEndpoint(pipe));

        assertTrue(pipe.closed.await(FakeEncoding.WAIT_SECONDS, TimeUnit.SECONDS), "the channel stayed open");
        final List<Message> notices = control.messages();
        assertEquals(3, notices.size());
        assertEquals(NoticeLevel.ERROR, ((Notice) notices.get(2)).level);
        single.connectionLost();
    }

    @Test
    void r12AWindowSizeResizesTheIndependentDisplayAndRebuildsTheEncoderAtTheNewSize() throws Exception {
        final VideoController apps = withScreens(snapshot(0, 1080, 2400, 0, 420));
        factory.then(new Script().frame(1, true, 0x65)).then(new Script().frame(2, true, 0x65));
        apps.configure(independent(0, 0, 0));
        final Pipe pipe = new Pipe();
        apps.videoChannelOpened(new StreamEndpoint(pipe));
        assertEquals(1, pipe.nextPacket().header.session);
        assertEquals(MediaKind.FRAME, pipe.nextPacket().header.kind);

        assertTrue(apps.resizeIndependent(1600, 1000));
        assertEquals("resize 7 1600x1000 420", screens.calls.get(screens.calls.size() - 1));
        assertEquals(1600, screens.shown.get(7).width());
        assertEquals(1000, screens.shown.get(7).height());

        apps.displayChanged(screens.shown.get(7));
        final Media.Packet rebuilt = pipe.nextPacket();
        assertEquals(2, rebuilt.header.session);
        assertEquals(1600, assertInstanceOf(VideoSessionInfo.class, rebuilt.session).displayWidth);
        assertEquals(1000, assertInstanceOf(VideoSessionInfo.class, rebuilt.session).displayHeight);
        assertEquals(MediaKind.FRAME, pipe.nextPacket().header.kind);
        apps.close();
    }

    @Test
    void r12AWindowSizeIsAlignedToEightAndCappedByTheVideosLongSide() {
        final VideoController apps = withScreens(snapshot(0, 1080, 2400, 0, 420));
        final ConfigureVideo limited = independent(0, 0, 0);
        limited.maxSize = 1200;
        apps.configure(limited);
        assertEquals(List.of("create 7 544x1200 210"), List.copyOf(screens.calls));

        assertTrue(apps.resizeIndependent(1601, 1003));
        assertEquals(List.of("create 7 544x1200 210", "resize 7 1200x752 210"), List.copyOf(screens.calls),
                "the window's size is aligned to 8 and kept within the video's long side while the density stays");
        apps.close();
    }

    @Test
    void r12AWindowSizeAlignedToTheSameSizeResizesNothing() {
        final VideoController apps = withScreens(snapshot(0, 1080, 2400, 0, 420));
        apps.configure(independent(0, 0, 0));
        assertTrue(apps.resizeIndependent(1083, 2402));
        assertEquals(List.of("create 7 1080x2400 420"), List.copyOf(screens.calls),
                "a window that rounds to the size the display already has is not resized");
        apps.close();
    }

    @Test
    void r12AWindowSizeWithoutAnIndependentDisplayIsNotTaken() {
        final VideoController apps = withScreens(snapshot(0, 1080, 2400, 0, 420));
        apps.configure(configure(VideoSource.DISPLAY));
        assertTrue(screens.calls.isEmpty());
        assertFalse(apps.resizeIndependent(1600, 1000), "a main-display session has no independent display to resize");
        assertTrue(screens.calls.isEmpty());
        apps.close();
    }

    @Test
    void r12AWindowSizeTheSystemRefusesIsReportedAndKeepsTheRecordedSize() throws Exception {
        final VideoController apps = withScreens(snapshot(0, 1080, 2400, 0, 420));
        final Pipe control = new Pipe();
        apps.controlConnected(new StreamEndpoint(control));
        apps.configure(independent(0, 0, 0));
        assertEquals(List.of("create 7 1080x2400 420"), List.copyOf(screens.calls));

        screens.refusesResize = true;
        assertFalse(apps.resizeIndependent(1600, 1000), "a size the system refuses is not in effect");
        assertEquals("create 7 1080x2400 420", screens.calls.get(screens.calls.size() - 1),
                "a refused resize is not recorded as done");
        final Notice refused = assertInstanceOf(Notice.class, control.messages().get(0));
        assertEquals(NoticeLevel.WARNING, refused.level);
        assertEquals(ErrorCode.CHANNEL_UNAVAILABLE, refused.code);
        assertTrue(refused.message.contains("1600x1000"), refused.message);
        apps.close();
    }
}
