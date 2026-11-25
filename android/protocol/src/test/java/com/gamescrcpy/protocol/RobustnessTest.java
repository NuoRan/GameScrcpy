package com.gamescrcpy.protocol;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertInstanceOf;
import static org.junit.jupiter.api.Assertions.assertNull;
import static org.junit.jupiter.api.Assertions.assertSame;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.junit.jupiter.api.Assertions.assertTrue;

import com.gamescrcpy.protocol.Enums.ErrorCode;
import com.gamescrcpy.protocol.Enums.MediaKind;
import com.gamescrcpy.protocol.Enums.StorageKind;
import com.gamescrcpy.protocol.Enums.TouchAction;
import com.gamescrcpy.protocol.Enums.VideoPriority;
import com.gamescrcpy.protocol.Messages.ClientHello;
import com.gamescrcpy.protocol.Messages.DeviceStatus;
import com.gamescrcpy.protocol.Messages.Display;
import com.gamescrcpy.protocol.Messages.GetClipboard;
import com.gamescrcpy.protocol.Messages.RequestFailed;
import com.gamescrcpy.protocol.Messages.RequestStorage;
import com.gamescrcpy.protocol.Messages.Storage;
import com.gamescrcpy.protocol.Messages.StorageVolume;
import com.gamescrcpy.protocol.Messages.SubscribeStatus;
import com.gamescrcpy.protocol.Messages.Text;
import com.gamescrcpy.protocol.Messages.TouchFrame;
import com.gamescrcpy.protocol.Messages.TouchPoint;
import com.gamescrcpy.protocol.Messages.Welcome;
import java.util.Arrays;
import java.util.List;
import java.util.SplittableRandom;
import org.junit.jupiter.api.DisplayName;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.function.Executable;

class RobustnessTest {

    private static void decodeEverywhere(byte[] data) {
        for (FrameContext context : FrameContext.values()) {
            for (Direction direction : Direction.values()) {
                try {
                    Codec.decodeFrame(context, direction, data, 0, data.length);
                } catch (DecodeException expected) {
                }
            }
        }
        for (MediaChannel channel : MediaChannel.values()) {
            try {
                Media.decodePacket(channel, data, 0, data.length);
            } catch (DecodeException expected) {
            }
        }
    }

    @Test
    void decodersNeverFailOutsideDecodeExceptionOnMutatedOrRandomInput() {
        final SplittableRandom random = new SplittableRandom(20261001L);
        final List<byte[]> seeds = List.of(
                Json.fromHex("01010000000b000101000080008000ffff"),
                Json.fromHex("8001000000164753435000010001020304050607080900010203040506"),
                Json.fromHex("0103000000070005616263"),
                Json.fromHex("02000001000000000000000000000000000000000000000e01043809600000000004380960"));

        int decodes = 0;
        for (byte[] seed : seeds) {
            for (int round = 0; round < 500; ++round) {
                byte[] mutated = seed.clone();
                switch (random.nextInt(3)) {
                    case 0 -> {
                        if (mutated.length > 0) {
                            mutated[random.nextInt(mutated.length)] ^= (byte) (1 << random.nextInt(8));
                        }
                    }
                    case 1 -> mutated = Arrays.copyOf(mutated, random.nextInt(mutated.length + 1));
                    default -> {
                        final int at = random.nextInt(mutated.length + 1);
                        final byte[] grown = new byte[mutated.length + 1];
                        System.arraycopy(mutated, 0, grown, 0, at);
                        grown[at] = (byte) random.nextInt(256);
                        System.arraycopy(mutated, at, grown, at + 1, mutated.length - at);
                        mutated = grown;
                    }
                }
                decodeEverywhere(mutated);
                ++decodes;
            }
        }
        for (int round = 0; round < 2000; ++round) {
            final byte[] noise = new byte[random.nextInt(64)];
            random.nextBytes(noise);
            decodeEverywhere(noise);
            ++decodes;
        }
        assertEquals(4000, decodes);
    }

    private static TouchFrame touchFrame(int videoSession, TouchPoint... points) {
        final TouchFrame frame = new TouchFrame();
        frame.videoSession = videoSession;
        for (TouchPoint point : points) {
            frame.points.add(point);
        }
        return frame;
    }

    @Test
    void touchFramesEncodeIntoACallerProvidedBuffer() {
        final TouchFrame frame = touchFrame(7, new TouchPoint(TouchAction.MOVE, 3, 100, 200, 0xFFFF));
        final byte[] buffer = new byte[Constants.FRAME_HEADER_SIZE + 11];
        assertEquals(buffer.length, Codec.encodeFrameInto(frame, buffer, 0));
        assertEquals("01010000000b0007010203006400c8ffff", Json.toHex(buffer));

        final byte[] tooSmall = new byte[Constants.FRAME_HEADER_SIZE + 10];
        assertEncodeError(EncodeError.BUFFER_TOO_SMALL, () -> Codec.encodeFrameInto(frame, tooSmall, 0));
    }

    @Test
    void decodingIntoALongLivedMessageReusesItsPoints() {
        final byte[] wire = Codec.encodeFrame(touchFrame(1, new TouchPoint(TouchAction.DOWN, 0, 1, 2, 3)));
        final TouchFrame reused = new TouchFrame();
        Codec.decodePayload(reused, wire, Constants.FRAME_HEADER_SIZE, wire.length - Constants.FRAME_HEADER_SIZE);
        final TouchPoint first = reused.points.get(0);
        Codec.decodePayload(reused, wire, Constants.FRAME_HEADER_SIZE, wire.length - Constants.FRAME_HEADER_SIZE);
        assertSame(first, reused.points.get(0));
        assertEquals(1, reused.points.size());
    }

    @Test
    void theEncoderRefusesFramesTheDecoderWouldReject() {
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE,
                () -> Codec.encodeFrame(touchFrame(1, new TouchPoint(TouchAction.DOWN, 32, 0, 0, 0))));
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(touchFrame(1)));
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(touchFrame(1,
                new TouchPoint(TouchAction.DOWN, 4, 0, 0, 0), new TouchPoint(TouchAction.MOVE, 4, 1, 1, 1))));

        final ClientHello hello = new ClientHello();
        hello.clientVersion = "v".repeat(33);
        assertEncodeError(EncodeError.FIELD_TOO_LONG, () -> Codec.encodeFrame(hello));

        final Text text = new Text();
        text.text = "unpaired \uD800 surrogate";
        assertEncodeError(EncodeError.MALFORMED_UTF8, () -> Codec.encodeFrame(text));

        final Welcome reserved = new Welcome();
        reserved.capabilities = 1L << 15;
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(reserved));

        final DeviceStatus overfull = new DeviceStatus();
        overfull.batteryPercent = 101;
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(overfull));
        final DeviceStatus negative = new DeviceStatus();
        negative.batteryPercent = -1;
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(negative));
        final DeviceStatus overloaded = new DeviceStatus();
        overloaded.cpuPermille = 1001;
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(overloaded));

        final SubscribeStatus tooOften = new SubscribeStatus();
        tooOften.on = true;
        tooOften.periodMs = SubscribeStatus.MIN_PERIOD_MS - 1;
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(tooOften));
        final SubscribeStatus tooRarely = new SubscribeStatus();
        tooRarely.on = true;
        tooRarely.periodMs = SubscribeStatus.MAX_PERIOD_MS + 1;
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(tooRarely));

        final Welcome tooManyDisplays = new Welcome();
        for (int i = 0; i < 17; ++i) {
            tooManyDisplays.displays.add(new Display());
        }
        assertEncodeError(EncodeError.FIELD_TOO_LONG, () -> Codec.encodeFrame(tooManyDisplays));

        final GetClipboard clipboard = new GetClipboard();
        clipboard.copyKey = null;
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(clipboard));

        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE,
                () -> Media.encodeFrame(MediaChannel.VIDEO, 0, Media.FLAG_KEY_FRAME, 0, 0, new byte[0]));
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE,
                () -> Media.encodeFrame(MediaChannel.VIDEO, 1, 0, 0, -1, new byte[0]));
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE,
                () -> Media.encodeFrame(MediaChannel.AUDIO, 1, 0, 0, 0x1_0000_0000L, new byte[0]));
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Media.writeHeader(
                new byte[Constants.MEDIA_HEADER_SIZE], 0, MediaChannel.VIDEO, MediaKind.CONFIG,
                Media.FLAG_DISCARDABLE, 1, 0, 0, 0));
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Media.writeHeader(
                new byte[Constants.MEDIA_HEADER_SIZE], 0, MediaChannel.VIDEO, MediaKind.CONFIG, 0, 1, 0, 7, 0));
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Media.encodeFrame(MediaChannel.VIDEO, 1,
                Media.FLAG_DISCARDABLE | Media.FLAG_REPEATED, 100, 0, new byte[] {1}));
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Media.encodeFrame(MediaChannel.VIDEO, 1,
                Media.FLAG_KEY_FRAME | Media.FLAG_DISCARDABLE | Media.FLAG_REPEATED, 100, 0, new byte[0]));
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE,
                () -> Media.encodeFrame(MediaChannel.VIDEO, 1, Media.FLAG_REPEATED, 100, 0, new byte[0]));
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Media.encodeFrame(MediaChannel.VIDEO, 1,
                Media.FLAG_DISCARDABLE | Media.FLAG_REPEATED, 100, 7, new byte[0]));
    }

    @Test
    void r12ARepeatedFrameCarriesNoPayloadAndIsAlwaysDiscardable() {
        final byte[] packet = Media.encodeFrame(MediaChannel.VIDEO, 3,
                Media.FLAG_DISCARDABLE | Media.FLAG_REPEATED, 100_000, 0, new byte[0]);
        final Media.Packet decoded = Media.decodePacket(MediaChannel.VIDEO, packet, 0, packet.length);
        assertEquals(MediaKind.FRAME, decoded.header.kind);
        assertTrue(decoded.header.repeated);
        assertFalse(decoded.header.keyFrame);
        assertTrue(decoded.header.discardable);
        assertEquals(100_000L, decoded.header.ptsUs);
        assertEquals(0, decoded.header.size);

        for (int flags : new int[] {0x05, 0x07, 0x04}) {
            final byte[] header = new byte[Constants.MEDIA_HEADER_SIZE];
            header[0] = (byte) MediaKind.FRAME.wireValue();
            header[1] = (byte) flags;
            header[3] = 1;
            final DecodeException refused = assertThrows(DecodeException.class,
                    () -> Media.decodeHeader(MediaChannel.VIDEO, header, 0, header.length));
            assertEquals(DecodeError.OUT_OF_RANGE, refused.error());
        }
        final byte[] onConfig = new byte[Constants.MEDIA_HEADER_SIZE];
        onConfig[0] = (byte) MediaKind.CONFIG.wireValue();
        onConfig[1] = 0x04;
        onConfig[3] = 1;
        final DecodeException wrongKind = assertThrows(DecodeException.class,
                () -> Media.decodeHeader(MediaChannel.VIDEO, onConfig, 0, onConfig.length));
        assertEquals(DecodeError.RESERVED_BITS_SET, wrongKind.error());
    }

    @Test
    void frameHeadersCanBeValidatedBeforeThePayloadArrives() {
        final byte[] frame = Json.fromHex("01010000000b000101000080008000ffff");
        final Codec.FrameHeader header = Codec.decodeFrameHeader(FrameContext.CONTROL, Direction.TO_SERVER,
                frame, 0, Constants.FRAME_HEADER_SIZE);
        assertEquals(MessageType.TOUCH_FRAME, header.type);
        assertEquals(11, header.length);
    }

    @Test
    void messageTypesAreFoundByNumber() {
        for (MessageType type : MessageType.values()) {
            assertSame(type, MessageType.fromCode(type.code()));
        }
        assertNull(MessageType.fromCode(0x01FF));
    }

    @Test
    void r10ThePicturePriorityMessageIsOneByteLongAndAnUnknownLevelIsRefused() {
        for (final VideoPriority priority : VideoPriority.values()) {
            final Messages.SetVideoPriority message = new Messages.SetVideoPriority();
            message.priority = priority;
            final byte[] frame = Codec.encodeFrame(message);
            assertEquals(Constants.FRAME_HEADER_SIZE + 1, frame.length);
            final Message decoded = Codec.decodeFrame(FrameContext.CONTROL, Direction.TO_SERVER, frame, 0,
                    frame.length);
            assertEquals(priority, ((Messages.SetVideoPriority) decoded).priority);
        }

        final DecodeException unknown = assertThrows(DecodeException.class,
                () -> Codec.decodeFrame(FrameContext.CONTROL, Direction.TO_SERVER,
                        Json.fromHex("02060000000103"), 0, 7));
        assertEquals(DecodeError.INVALID_ENUM, unknown.error());
    }

    @Test
    void r12RestartVideoCarriesItsReasonInOneByteAndConfigureVideoEndsWithTheEncoderName() {
        final Messages.RestartVideo restart = new Messages.RestartVideo();
        assertEquals(Messages.RestartVideo.REASON_KEY_FRAME_TIMEOUT, restart.reason);
        final byte[] frame = Codec.encodeFrame(restart);
        assertEquals("02070000000101", Json.toHex(frame));
        final Message decoded = Codec.decodeFrame(FrameContext.CONTROL, Direction.TO_SERVER, frame, 0,
                frame.length);
        assertEquals(1, ((Messages.RestartVideo) decoded).reason);

        final Messages.ConfigureVideo automatic = new Messages.ConfigureVideo();
        final byte[] bare = Codec.encodeFrame(automatic);
        assertEquals(0, bare[bare.length - 9]);
        assertEquals("", ((Messages.ConfigureVideo) Codec.decodeFrame(FrameContext.CONTROL, Direction.TO_SERVER,
                bare, 0, bare.length)).encoder);

        automatic.encoder = "c2.android.avc.encoder";
        final byte[] named = Codec.encodeFrame(automatic);
        assertEquals(bare.length + automatic.encoder.length(), named.length);
        assertEquals(automatic.encoder, ((Messages.ConfigureVideo) Codec.decodeFrame(FrameContext.CONTROL,
                Direction.TO_SERVER, named, 0, named.length)).encoder);

        automatic.encoder = "e".repeat(Messages.ConfigureVideo.MAX_ENCODER_NAME + 1);
        assertEncodeError(EncodeError.FIELD_TOO_LONG, () -> Codec.encodeFrame(automatic));

        final byte[] withoutName = Arrays.copyOf(bare, bare.length - 9);
        final DecodeException truncated = assertThrows(DecodeException.class,
                () -> Codec.decodeFrame(FrameContext.CONTROL, Direction.TO_SERVER, withoutName, 0,
                        withoutName.length));
        assertEquals(DecodeError.TRUNCATED, truncated.error());
    }

    @Test
    void r12ResizeDisplayCarriesTheNewSizeOfAnIndependentDisplayInFourBytes() {
        final Messages.ResizeDisplay resize = new Messages.ResizeDisplay();
        resize.width = 1080;
        resize.height = 2400;
        final byte[] frame = Codec.encodeFrame(resize);
        assertEquals("02080000000404380960", Json.toHex(frame));
        final Message decoded = Codec.decodeFrame(FrameContext.CONTROL, Direction.TO_SERVER, frame, 0,
                frame.length);
        assertEquals(1080, ((Messages.ResizeDisplay) decoded).width);
        assertEquals(2400, ((Messages.ResizeDisplay) decoded).height);

        resize.width = Messages.ResizeDisplay.MINIMUM_SIDE;
        resize.height = Messages.ResizeDisplay.MAXIMUM_SIDE;
        final byte[] widest = Codec.encodeFrame(resize);
        final Messages.ResizeDisplay readBack = (Messages.ResizeDisplay) Codec.decodeFrame(FrameContext.CONTROL,
                Direction.TO_SERVER, widest, 0, widest.length);
        assertEquals(Messages.ResizeDisplay.MINIMUM_SIDE, readBack.width);
        assertEquals(Messages.ResizeDisplay.MAXIMUM_SIDE, readBack.height);

        resize.width = Messages.ResizeDisplay.MINIMUM_SIDE - 1;
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(resize));
        resize.width = 1080;
        resize.height = Messages.ResizeDisplay.MAXIMUM_SIDE + 1;
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(resize));

        final DecodeException tooWide = assertThrows(DecodeException.class,
                () -> Codec.decodeFrame(FrameContext.CONTROL, Direction.TO_SERVER,
                        Json.fromHex("02080000000420010438"), 0, 10));
        assertEquals(DecodeError.OUT_OF_RANGE, tooWide.error());

        final DecodeException shortFrame = assertThrows(DecodeException.class,
                () -> Codec.decodeFrame(FrameContext.CONTROL, Direction.TO_SERVER,
                        Json.fromHex("0208000000020438"), 0, 8));
        assertEquals(DecodeError.TRUNCATED, shortFrame.error());

        final DecodeException trailing = assertThrows(DecodeException.class,
                () -> Codec.decodeFrame(FrameContext.CONTROL, Direction.TO_SERVER,
                        Json.fromHex("0208000000050438096000"), 0, 11));
        assertEquals(DecodeError.TRAILING_BYTES, trailing.error());

        final DecodeException wrongDirection = assertThrows(DecodeException.class,
                () -> Codec.decodeFrame(FrameContext.CONTROL, Direction.TO_CLIENT, frame, 0, frame.length));
        assertEquals(DecodeError.WRONG_DIRECTION, wrongDirection.error());
    }

    @Test
    void r12ConfigureVideoCarriesTheCropAfterTheEncoderNameAndAVideoSessionSaysWhichPartItCovers() {
        final Messages.ConfigureVideo whole = new Messages.ConfigureVideo();
        final byte[] plain = Codec.encodeFrame(whole);
        final Messages.ConfigureVideo readWhole = (Messages.ConfigureVideo) Codec.decodeFrame(FrameContext.CONTROL,
                Direction.TO_SERVER, plain, 0, plain.length);
        assertEquals(0, readWhole.cropX);
        assertEquals(0, readWhole.cropY);
        assertEquals(0, readWhole.cropWidth);
        assertEquals(0, readWhole.cropHeight);

        final Messages.ConfigureVideo cropped = new Messages.ConfigureVideo();
        cropped.displayId = 1;
        cropped.cropX = 120;
        cropped.cropY = 240;
        cropped.cropWidth = 1080;
        cropped.cropHeight = 1440;
        final byte[] box = Codec.encodeFrame(cropped);
        assertEquals(plain.length, box.length);
        final Messages.ConfigureVideo readBox = (Messages.ConfigureVideo) Codec.decodeFrame(FrameContext.CONTROL,
                Direction.TO_SERVER, box, 0, box.length);
        assertEquals(1, readBox.displayId);
        assertEquals(120, readBox.cropX);
        assertEquals(240, readBox.cropY);
        assertEquals(1080, readBox.cropWidth);
        assertEquals(1440, readBox.cropHeight);

        final Messages.ConfigureVideo half = new Messages.ConfigureVideo();
        half.cropX = 65535;
        half.cropY = 200;
        half.cropWidth = 0;
        half.cropHeight = 1440;
        final byte[] halfBox = Codec.encodeFrame(half);
        final Messages.ConfigureVideo readHalf = (Messages.ConfigureVideo) Codec.decodeFrame(FrameContext.CONTROL,
                Direction.TO_SERVER, halfBox, 0, halfBox.length);
        assertEquals(0, readHalf.cropWidth);
        assertEquals(1440, readHalf.cropHeight);

        final byte[] withoutCrop = Arrays.copyOf(plain, plain.length - 8);
        final DecodeException cut = assertThrows(DecodeException.class,
                () -> Codec.decodeFrame(FrameContext.CONTROL, Direction.TO_SERVER, withoutCrop, 0,
                        withoutCrop.length));
        assertEquals(DecodeError.TRUNCATED, cut.error());

        final Messages.VideoSessionInfo info = new Messages.VideoSessionInfo();
        info.frameWidth = 1080;
        info.frameHeight = 1440;
        info.displayId = 1;
        info.displayWidth = 1080;
        info.displayHeight = 2400;
        info.cropY = 240;
        info.cropWidth = 1080;
        info.cropHeight = 1440;
        final byte[] session = Media.encodeVideoSession(7, info);
        final Media.Packet read = Media.decodePacket(MediaChannel.VIDEO, session, 0, session.length);
        assertEquals(7, read.header.session);
        final Messages.VideoSessionInfo readSession = (Messages.VideoSessionInfo) read.session;
        assertEquals(1, (int) readSession.displayId);
        assertEquals(240, readSession.cropY);
        assertEquals(1080, readSession.cropWidth);
        assertEquals(1440, readSession.cropHeight);
        assertEquals(Constants.MEDIA_HEADER_SIZE + 22, session.length);
    }

    @Test
    void r12AVideoSessionWrittenBeforeTheCropFieldsReadsAsAnUncroppedPictureAsRecordingsHoldIt() {
        final Messages.VideoSessionInfo info = new Messages.VideoSessionInfo();
        info.frameWidth = 1080;
        info.frameHeight = 2400;
        info.displayId = 2;
        info.displayWidth = 1080;
        info.displayHeight = 2400;
        info.rotation = 1;
        info.cropX = 7;
        info.cropY = 9;
        info.cropWidth = 100;
        info.cropHeight = 200;
        final byte[] encoded = Media.encodeVideoSession(3, info);
        assertEquals(Constants.MEDIA_HEADER_SIZE + Constants.VIDEO_SESSION_SIZE, encoded.length);

        final byte[] old = withSessionPayload(encoded, Constants.UNCROPPED_VIDEO_SESSION_SIZE);
        final Media.Packet read = Media.decodePacket(MediaChannel.VIDEO, old, 0, old.length);
        final Messages.VideoSessionInfo readSession = (Messages.VideoSessionInfo) read.session;
        assertEquals(1080, readSession.frameWidth);
        assertEquals(2400, readSession.frameHeight);
        assertEquals(2, (int) readSession.displayId);
        assertEquals(1, readSession.rotation);
        assertEquals(0, readSession.cropX);
        assertEquals(0, readSession.cropY);
        assertEquals(0, readSession.cropWidth);
        assertEquals(0, readSession.cropHeight);

        final byte[] partial = withSessionPayload(encoded, Constants.UNCROPPED_VIDEO_SESSION_SIZE + 4);
        final DecodeException cut = assertThrows(DecodeException.class,
                () -> Media.decodePacket(MediaChannel.VIDEO, partial, 0, partial.length));
        assertEquals(DecodeError.TRUNCATED, cut.error());
        final byte[] longer = withSessionPayload(encoded, Constants.VIDEO_SESSION_SIZE + 1);
        final DecodeException trailing = assertThrows(DecodeException.class,
                () -> Media.decodePacket(MediaChannel.VIDEO, longer, 0, longer.length));
        assertEquals(DecodeError.TRAILING_BYTES, trailing.error());
    }

    private static byte[] withSessionPayload(byte[] packet, int length) {
        final byte[] changed = new byte[Constants.MEDIA_HEADER_SIZE + length];
        System.arraycopy(packet, 0, changed, 0, Math.min(packet.length, changed.length));
        changed[16] = (byte) (length >>> 24);
        changed[17] = (byte) (length >>> 16);
        changed[18] = (byte) (length >>> 8);
        changed[19] = (byte) length;
        return changed;
    }

    @Test
    void theCompanionContextAdmitsItsOwnMessagesAndTheKeepAliveMessagesOnly() {
        assertTrue(FrameContext.COMPANION.allows(MessageType.COMPANION_HELLO));
        assertTrue(FrameContext.COMPANION.allows(MessageType.OVERLAY_CHANGED));
        assertTrue(FrameContext.COMPANION.allows(MessageType.PING));
        assertTrue(FrameContext.COMPANION.allows(MessageType.PONG));
        assertTrue(FrameContext.COMPANION.allows(MessageType.GOODBYE));
        assertTrue(FrameContext.COMPANION.allows(MessageType.SERVER_GOODBYE));
        assertFalse(FrameContext.COMPANION.allows(MessageType.RECEIVER_REPORT));
        assertFalse(FrameContext.COMPANION.allows(MessageType.NOTICE));
        assertFalse(FrameContext.COMPANION.allows(MessageType.TOUCH_FRAME));
        assertFalse(FrameContext.CONTROL.allows(MessageType.CURSOR_STATE));
        assertTrue(FrameContext.CONTROL.allows(MessageType.PING));
        assertEquals(16 * 1024, FrameContext.COMPANION.payloadLimit());

        final Messages.CompanionHello tooLong = new Messages.CompanionHello();
        tooLong.token = new byte[Constants.COMPANION_TOKEN_SIZE + 1];
        assertEncodeError(EncodeError.FIELD_TOO_LONG, () -> Codec.encodeFrame(tooLong));

        final Messages.CursorState reserved = new Messages.CursorState();
        reserved.flags = 4;
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(reserved));
    }

    @Test
    void theCompanionsScreenshotMessagesStayInTheirContextAndWithinTheirLimits() {
        for (MessageType type : List.of(MessageType.SCREENSHOT_REQUEST, MessageType.SCREENSHOT_CHUNK,
                MessageType.SCREENSHOT_FAILED)) {
            assertTrue(FrameContext.COMPANION.allows(type));
            assertFalse(FrameContext.CONTROL.allows(type));
            assertFalse(FrameContext.BULK.allows(type));
        }
        assertTrue((Constants.MAX_SCREENSHOT_CHUNKS - 1) * Constants.MAX_SCREENSHOT_CHUNK < Constants.MAX_SCREENSHOT_BYTES);
        assertTrue(Constants.MAX_SCREENSHOT_BYTES <= Constants.MAX_SCREENSHOT_CHUNKS * Constants.MAX_SCREENSHOT_CHUNK);

        final Messages.ScreenshotRequest request = new Messages.ScreenshotRequest();
        assertEquals(0, request.maxSide);
        assertEquals(Constants.DEFAULT_SCREENSHOT_QUALITY, request.quality);

        final Messages.ScreenshotChunk last = new Messages.ScreenshotChunk();
        last.requestId = 9;
        last.index = Constants.MAX_SCREENSHOT_CHUNKS - 1;
        last.total = Constants.MAX_SCREENSHOT_CHUNKS;
        last.data = new byte[Constants.MAX_SCREENSHOT_CHUNK];
        final byte[] wire = Codec.encodeFrame(last);
        assertTrue(wire.length <= Constants.FRAME_HEADER_SIZE + FrameContext.COMPANION.payloadLimit());
        final Messages.ScreenshotChunk decoded = (Messages.ScreenshotChunk) Codec.decodeFrame(FrameContext.COMPANION,
                Direction.TO_CLIENT, wire, 0, wire.length);
        assertEquals(Constants.MAX_SCREENSHOT_CHUNKS - 1, decoded.index);
        assertEquals(Constants.MAX_SCREENSHOT_CHUNK, decoded.data.length);

        final Messages.ScreenshotChunk beyond = new Messages.ScreenshotChunk();
        beyond.index = 3;
        beyond.total = 3;
        beyond.data = new byte[1];
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(beyond));
        final Messages.ScreenshotChunk none = new Messages.ScreenshotChunk();
        none.total = 0;
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(none));
        final Messages.ScreenshotChunk many = new Messages.ScreenshotChunk();
        many.total = Constants.MAX_SCREENSHOT_CHUNKS + 1;
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(many));
        final Messages.ScreenshotChunk oversize = new Messages.ScreenshotChunk();
        oversize.data = new byte[Constants.MAX_SCREENSHOT_CHUNK + 1];
        assertEncodeError(EncodeError.FIELD_TOO_LONG, () -> Codec.encodeFrame(oversize));

        final Messages.ScreenshotRequest dull = new Messages.ScreenshotRequest();
        dull.quality = 0;
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(dull));
        final Messages.ScreenshotRequest sharp = new Messages.ScreenshotRequest();
        sharp.quality = 101;
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(sharp));

        final Messages.ScreenshotFailed wordy = new Messages.ScreenshotFailed();
        wordy.message = "x".repeat(1025);
        assertEncodeError(EncodeError.FIELD_TOO_LONG, () -> Codec.encodeFrame(wordy));
        final Messages.ScreenshotFailed blank = new Messages.ScreenshotFailed();
        blank.reason = null;
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(blank));
    }

    @Test
    @DisplayName("R11: the reason an overlay cannot be added is a version 3 message from the phone on the companion link")
    void theOverlayProblemIsAVersion3MessageFromThePhoneOnTheCompanionLink() {
        assertTrue(FrameContext.COMPANION.allows(MessageType.OVERLAY_PROBLEM));
        assertFalse(FrameContext.CONTROL.allows(MessageType.OVERLAY_PROBLEM));
        assertFalse(FrameContext.HANDSHAKE.allows(MessageType.OVERLAY_PROBLEM));
        assertEquals(Direction.TO_CLIENT, MessageType.OVERLAY_PROBLEM.direction());
    }

    @Test
    @DisplayName("ADR-0112: the companion's settings snapshot and setting change stay in their context and ranges")
    void theCompanionsSettingsMessagesStayInTheirContextAndWithinTheirRanges() {
        for (MessageType type : List.of(MessageType.COMPANION_SETTINGS, MessageType.COMPANION_SETTING_CHANGE)) {
            assertTrue(FrameContext.COMPANION.allows(type));
            assertFalse(FrameContext.CONTROL.allows(type));
            assertFalse(FrameContext.HANDSHAKE.allows(type));
        }
        assertEquals(Direction.TO_SERVER, MessageType.COMPANION_SETTINGS.direction());
        assertEquals(Direction.TO_CLIENT, MessageType.COMPANION_SETTING_CHANGE.direction());
        assertEquals(4, Constants.COMPANION_VERSION);
        assertEquals(4, new Messages.CompanionHello().version);

        final Messages.CompanionSettings longest = new Messages.CompanionSettings();
        longest.name = "n".repeat(Constants.MAX_COMPUTER_NAME);
        longest.accent = Constants.ACCENT_MASK;
        longest.applied = 0xFFFF_FFFFL;
        longest.cursorSize = Enums.CursorSize.LARGE;
        longest.cursorStyle = Enums.CursorStyle.DOT;
        longest.hintBar = Enums.HintBar.TOP;
        final byte[] wire = Codec.encodeFrame(longest);
        final Messages.CompanionSettings decoded = (Messages.CompanionSettings) Codec.decodeFrame(
                FrameContext.COMPANION, Direction.TO_SERVER, wire, 0, wire.length);
        assertEquals(longest.name, decoded.name);
        assertEquals(Constants.ACCENT_MASK, decoded.accent);
        assertEquals(Constants.DEFAULT_PHONE_HINT_OPACITY, decoded.hintOpacity);
        assertTrue(decoded.ime && decoded.autoConnect && !decoded.cursor && !decoded.hints);
        assertEquals(Enums.CursorSize.LARGE, decoded.cursorSize);
        assertEquals(Enums.CursorStyle.DOT, decoded.cursorStyle);
        assertEquals(Enums.HintBar.TOP, decoded.hintBar);

        final Messages.CompanionSettings defaults = new Messages.CompanionSettings();
        assertEquals(Enums.CursorSize.MEDIUM, defaults.cursorSize);
        assertEquals(Enums.CursorStyle.ARROW, defaults.cursorStyle);
        assertEquals(Enums.HintBar.BOTTOM, defaults.hintBar);

        final Messages.CompanionSettings named = new Messages.CompanionSettings();
        named.name = "n".repeat(Constants.MAX_COMPUTER_NAME + 1);
        assertEncodeError(EncodeError.FIELD_TOO_LONG, () -> Codec.encodeFrame(named));
        final Messages.CompanionSettings tinted = new Messages.CompanionSettings();
        tinted.accent = 0x01FF_6B3DL;
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(tinted));
        for (int opacity : new int[] {Constants.MIN_PHONE_HINT_OPACITY - 1, Constants.MAX_PHONE_HINT_OPACITY + 1}) {
            final Messages.CompanionSettings faint = new Messages.CompanionSettings();
            faint.hintOpacity = opacity;
            assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(faint));
        }
        final Messages.CompanionSettings shortId = new Messages.CompanionSettings();
        shortId.computer = new byte[Constants.COMPANION_COMPUTER_ID_SIZE - 1];
        assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(shortId));

        assertTrue(Codec.encodeFrame(change(1, Enums.CompanionItem.CURSOR, 1)).length > 0);
        assertTrue(Codec.encodeFrame(change(1, Enums.CompanionItem.HINT_OPACITY, 10)).length > 0);
        assertTrue(Codec.encodeFrame(change(1, Enums.CompanionItem.CURSOR_SIZE, 2)).length > 0);
        assertTrue(Codec.encodeFrame(change(1, Enums.CompanionItem.CURSOR_STYLE, 1)).length > 0);
        assertTrue(Codec.encodeFrame(change(1, Enums.CompanionItem.HINT_BAR, 1)).length > 0);
        for (Messages.CompanionSettingChange wrong : List.of(change(0, Enums.CompanionItem.CURSOR, 1),
                change(1, Enums.CompanionItem.IME, 2), change(1, Enums.CompanionItem.AUTO_CONNECT, 60),
                change(1, Enums.CompanionItem.HINT_OPACITY, 9), change(1, Enums.CompanionItem.HINT_OPACITY, 101),
                change(1, Enums.CompanionItem.CURSOR_SIZE, 3), change(1, Enums.CompanionItem.CURSOR_STYLE, 2),
                change(1, Enums.CompanionItem.HINT_BAR, 2), change(1, null, 1))) {
            assertEncodeError(EncodeError.VALUE_OUT_OF_RANGE, () -> Codec.encodeFrame(wrong));
        }
    }

    private static Messages.CompanionSettingChange change(long number, Enums.CompanionItem item, int value) {
        final Messages.CompanionSettingChange change = new Messages.CompanionSettingChange();
        change.change = number;
        change.item = item;
        change.value = value;
        return change;
    }

    @Test
    void aPhoneStatusStartsOutUnknownInEveryItemAndTravelsOnTheControlChannel() {
        final byte[] unknown = Codec.encodeFrame(new DeviceStatus());
        assertEquals("830500000006ff008000ffff", Json.toHex(unknown));
        final DeviceStatus decoded = (DeviceStatus) Codec.decodeFrame(FrameContext.CONTROL, Direction.TO_CLIENT,
                unknown, 0, unknown.length);
        assertEquals(DeviceStatus.UNKNOWN_BATTERY, decoded.batteryPercent);
        assertFalse(decoded.charging);
        assertEquals(DeviceStatus.UNKNOWN_TEMPERATURE, decoded.temperatureDeciC);
        assertEquals(DeviceStatus.UNKNOWN_CPU, decoded.cpuPermille);

        assertTrue(FrameContext.CONTROL.allows(MessageType.SUBSCRIBE_STATUS));
        assertTrue(FrameContext.CONTROL.allows(MessageType.DEVICE_STATUS));
        assertFalse(FrameContext.COMPANION.allows(MessageType.DEVICE_STATUS));
        assertEquals(Constants.CAPABILITY_DEVICE_STATUS, Constants.CAPABILITY_MASK & Constants.CAPABILITY_DEVICE_STATUS);
        assertEquals(Constants.CAPABILITY_SCREEN_STATE, Constants.CAPABILITY_MASK & Constants.CAPABILITY_SCREEN_STATE);
        assertEquals(Constants.CAPABILITY_INPUT, Constants.CAPABILITY_MASK & Constants.CAPABILITY_INPUT);
        assertEquals(1L << 14, Constants.CAPABILITY_INPUT);
        assertTrue(FrameContext.CONTROL.allows(MessageType.SCREEN_STATE));
        assertFalse(FrameContext.BULK.allows(MessageType.SCREEN_STATE));
    }

    @Test
    @DisplayName("R11: a request that arrives without a bulk channel is answered on the control channel")
    void r11RequestFailedMayTravelOnTheControlChannel() {
        assertTrue(FrameContext.CONTROL.allows(MessageType.REQUEST_FAILED));
        assertTrue(FrameContext.BULK.allows(MessageType.REQUEST_FAILED));
        assertFalse(FrameContext.COMPANION.allows(MessageType.REQUEST_FAILED));
        assertFalse(FrameContext.HANDSHAKE.allows(MessageType.REQUEST_FAILED));

        final RequestFailed failed = new RequestFailed();
        failed.requestId = 7;
        failed.code = ErrorCode.CHANNEL_UNAVAILABLE;
        failed.message = "the bulk channel is not open";
        final byte[] frame = Codec.encodeFrame(failed);
        final RequestFailed decoded = assertInstanceOf(RequestFailed.class,
                Codec.decodeFrame(FrameContext.CONTROL, Direction.TO_CLIENT, frame, 0, frame.length));
        assertEquals(7, decoded.requestId);
        assertEquals(ErrorCode.CHANNEL_UNAVAILABLE, decoded.code);
        assertEquals("the bulk channel is not open", decoded.message);
    }

    @Test
    @DisplayName("R12: a notice names a part this phone cannot use apart from an operation that failed")
    void r12ANoticeNamesAPartThatCannotBeUsedApartFromAnOperationThatFailed() {
        assertEquals(11, Enums.NoticeTopic.VIDEO.wireValue());
        final List<Enums.NoticeTopic> parts = List.of(Enums.NoticeTopic.PART_CLIPBOARD,
                Enums.NoticeTopic.PART_SCREEN_POWER, Enums.NoticeTopic.PART_SCREEN_STATE,
                Enums.NoticeTopic.PART_ORIENTATION_LOCK, Enums.NoticeTopic.PART_SETTINGS,
                Enums.NoticeTopic.PART_SHOW_TOUCHES, Enums.NoticeTopic.PART_STAY_AWAKE,
                Enums.NoticeTopic.PART_FOREGROUND_APP, Enums.NoticeTopic.PART_APPS,
                Enums.NoticeTopic.PART_SCREENSHOTS, Enums.NoticeTopic.PART_BATTERY,
                Enums.NoticeTopic.PART_DISPLAY, Enums.NoticeTopic.PART_SYSTEM_PANEL);
        final List<String> names = List.of("partClipboard", "partScreenPower", "partScreenState",
                "partOrientationLock", "partSettings", "partShowTouches", "partStayAwake", "partForegroundApp",
                "partApps", "partScreenshots", "partBattery", "partDisplay", "partSystemPanel");
        assertEquals(parts.size(), names.size());
        assertEquals(12, parts.get(0).wireValue());
        assertEquals(24, parts.get(parts.size() - 1).wireValue());
        for (int i = 0; i < parts.size(); ++i) {
            final Enums.NoticeTopic part = parts.get(i);
            assertEquals(names.get(i), part.specName());
            assertEquals(part, Enums.NoticeTopic.CODEC.fromWire(12 + i));
            final Messages.Notice sent = new Messages.Notice();
            sent.level = Enums.NoticeLevel.WARNING;
            sent.code = ErrorCode.PERMISSION_DENIED;
            sent.topic = part;
            sent.message = "the part cannot be used";
            final byte[] frame = Codec.encodeFrame(sent);
            final Messages.Notice decoded = assertInstanceOf(Messages.Notice.class,
                    Codec.decodeFrame(FrameContext.CONTROL, Direction.TO_CLIENT, frame, 0, frame.length));
            assertEquals(part, decoded.topic);
            assertEquals(sent.message, decoded.message);
        }

        final byte[] unknown = Json.fromHex("840300000006010000190000");
        final DecodeException refused = assertThrows(DecodeException.class,
                () -> Codec.decodeFrame(FrameContext.CONTROL, Direction.TO_CLIENT, unknown, 0, unknown.length));
        assertEquals(DecodeError.INVALID_ENUM, refused.error());
    }

    @Test
    @DisplayName("R12: storage carries the internal volume and the SD card, each kind at most once")
    void r12StorageCarriesEachVolumeKindAtMostOnce() {
        assertEquals(1L << 15, Constants.CAPABILITY_STORAGE);
        assertEquals(Constants.CAPABILITY_STORAGE, Constants.CAPABILITY_MASK & Constants.CAPABILITY_STORAGE);
        assertTrue(FrameContext.CONTROL.allows(MessageType.REQUEST_STORAGE));
        assertTrue(FrameContext.BULK.allows(MessageType.STORAGE));
        assertFalse(FrameContext.CONTROL.allows(MessageType.STORAGE));
        assertFalse(FrameContext.BULK.allows(MessageType.REQUEST_STORAGE));

        final RequestStorage request = new RequestStorage();
        request.requestId = 5;
        final byte[] frame = Codec.encodeFrame(request);
        assertEquals("030d00000004" + "00000005", Json.toHex(frame));
        final RequestStorage asked = assertInstanceOf(RequestStorage.class,
                Codec.decodeFrame(FrameContext.CONTROL, Direction.TO_SERVER, frame, 0, frame.length));
        assertEquals(5, asked.requestId);

        final Storage storage = new Storage();
        storage.requestId = 1;
        final StorageVolume internal = new StorageVolume();
        internal.kind = StorageKind.INTERNAL;
        internal.totalBytes = 255_443_812_352L;
        internal.freeBytes = 103_079_215_104L;
        storage.volumes.add(internal);
        final StorageVolume card = new StorageVolume();
        card.kind = StorageKind.REMOVABLE;
        card.totalBytes = 1;
        card.freeBytes = 0;
        storage.volumes.add(card);
        final byte[] encoded = Codec.encodeFrame(storage);
        final Storage decoded = assertInstanceOf(Storage.class,
                Codec.decodeFrame(FrameContext.BULK, Direction.TO_CLIENT, encoded, 0, encoded.length));
        assertEquals(1, decoded.requestId);
        assertEquals(2, decoded.volumes.size());
        assertEquals(StorageKind.INTERNAL, decoded.volumes.get(0).kind);
        assertEquals(255_443_812_352L, decoded.volumes.get(0).totalBytes);
        assertEquals(103_079_215_104L, decoded.volumes.get(0).freeBytes);
        assertEquals(StorageKind.REMOVABLE, decoded.volumes.get(1).kind);
        assertEquals(1, decoded.volumes.get(1).totalBytes);
        assertEquals(0, decoded.volumes.get(1).freeBytes);

        final Storage twice = new Storage();
        twice.requestId = 2;
        final StorageVolume first = new StorageVolume();
        final StorageVolume second = new StorageVolume();
        second.kind = StorageKind.REMOVABLE;
        twice.volumes.add(first);
        twice.volumes.add(second);
        twice.volumes.add(first);
        assertFalse(twice.isValid());

        final Storage three = new Storage();
        three.volumes.add(first);
        three.volumes.add(second);
        three.volumes.add(new StorageVolume());
        assertEncodeError(EncodeError.FIELD_TOO_LONG, () -> Codec.encodeFrame(three));

        final byte[] unknownKind = Json.fromHex("850500000016" + "00000001" + "01" + "02" + "0000000000000001"
                + "0000000000000000");
        final DecodeException refusedKind = assertThrows(DecodeException.class,
                () -> Codec.decodeFrame(FrameContext.BULK, Direction.TO_CLIENT, unknownKind, 0, unknownKind.length));
        assertEquals(DecodeError.INVALID_ENUM, refusedKind.error());
    }

    @Test
    void utf8ValidationIsStrict() {
        assertTrue(validHex("706c61696e"));
        assertTrue(validHex("e4bda0e5a5bd"));
        assertTrue(validHex("f09f8eae"));
        assertFalse(validHex("c080"));
        assertFalse(validHex("e08080"));
        assertFalse(validHex("eda080"));
        assertFalse(validHex("f4908080"));
        assertFalse(validHex("e4bd"));
        assertFalse(validHex("80"));
    }

    private static boolean validHex(String hex) {
        final byte[] bytes = Json.fromHex(hex);
        return Utf8.isValid(bytes, 0, bytes.length);
    }

    private static void assertEncodeError(EncodeError expected, Executable action) {
        assertEquals(expected, assertThrows(EncodeException.class, action).error());
    }
}
