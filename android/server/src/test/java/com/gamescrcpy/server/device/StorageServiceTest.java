package com.gamescrcpy.server.device;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertInstanceOf;
import static org.junit.jupiter.api.Assertions.assertTrue;

import com.gamescrcpy.protocol.Codec;
import com.gamescrcpy.protocol.Direction;
import com.gamescrcpy.protocol.Enums.ErrorCode;
import com.gamescrcpy.protocol.Enums.StorageKind;
import com.gamescrcpy.protocol.FrameContext;
import com.gamescrcpy.protocol.Message;
import com.gamescrcpy.protocol.Messages.RequestFailed;
import com.gamescrcpy.protocol.Messages.RequestStorage;
import com.gamescrcpy.protocol.Messages.Storage;
import com.gamescrcpy.protocol.Messages.StorageVolume;
import com.gamescrcpy.server.transport.FrameEndpoint;
import java.io.IOException;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.TimeUnit;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.DisplayName;
import org.junit.jupiter.api.Test;

class StorageServiceTest {

    private static final long WAIT_SECONDS = 5;

    private static final class Bulk implements FrameEndpoint {
        final BlockingQueue<Message> written = new LinkedBlockingQueue<>();

        @Override
        public Message read(FrameContext context) throws IOException {
            throw new IOException("write only");
        }

        @Override
        public void write(Message message) {
            final byte[] frame = Codec.encodeFrame(message);
            written.add(Codec.decodeFrame(FrameContext.BULK, Direction.TO_CLIENT, frame, 0, frame.length));
        }

        @Override
        public void setReadTimeout(int milliseconds) {
        }

        @Override
        public void close() {
        }

        Message next() throws InterruptedException {
            final Message message = written.poll(WAIT_SECONDS, TimeUnit.SECONDS);
            if (message == null) {
                throw new AssertionError("nothing was written to the bulk channel");
            }
            return message;
        }
    }

    private static final class Phone implements StorageService.Platform {
        final List<StorageVolume> volumes = new ArrayList<>();
        volatile CountDownLatch gate = new CountDownLatch(0);
        volatile BulkRequests.Failure failure;

        @Override
        public List<StorageVolume> volumes() throws BulkRequests.Failure {
            await(gate);
            if (failure != null) {
                throw failure;
            }
            return volumes;
        }
    }

    private final Phone phone = new Phone();
    private final BlockingQueue<Message> control = new LinkedBlockingQueue<>();
    private final BulkRequests shared = new BulkRequests(control::add);
    private final StorageService storage = new StorageService(phone, shared);

    @AfterEach
    void tearDown() {
        storage.close();
        shared.close();
    }

    private static void await(CountDownLatch gate) {
        try {
            gate.await(WAIT_SECONDS, TimeUnit.SECONDS);
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
        }
    }

    private static StorageVolume volume(StorageKind kind, long total, long free) {
        final StorageVolume volume = new StorageVolume();
        volume.kind = kind;
        volume.totalBytes = total;
        volume.freeBytes = free;
        return volume;
    }

    private static RequestStorage request(long requestId) {
        final RequestStorage request = new RequestStorage();
        request.requestId = requestId;
        return request;
    }

    private Bulk opened() {
        final Bulk bulk = new Bulk();
        shared.bulkOpened(bulk);
        return bulk;
    }

    @Test
    @DisplayName("R12: a storage answer carries the internal volume and the SD card with their bytes")
    void r12AStorageAnswerCarriesEveryVolumeWithItsBytes() throws Exception {
        final Bulk bulk = opened();
        phone.volumes.add(volume(StorageKind.INTERNAL, 255_443_812_352L, 103_079_215_104L));
        phone.volumes.add(volume(StorageKind.REMOVABLE, 127_865_454_592L, 63_872_719_253L));

        storage.read(request(4));

        final Storage answer = assertInstanceOf(Storage.class, bulk.next());
        assertEquals(4, answer.requestId);
        assertEquals(2, answer.volumes.size());
        assertEquals(StorageKind.INTERNAL, answer.volumes.get(0).kind);
        assertEquals(255_443_812_352L, answer.volumes.get(0).totalBytes);
        assertEquals(103_079_215_104L, answer.volumes.get(0).freeBytes);
        assertEquals(StorageKind.REMOVABLE, answer.volumes.get(1).kind);
        assertEquals(127_865_454_592L, answer.volumes.get(1).totalBytes);
    }

    @Test
    @DisplayName("R12: a phone without an SD card answers with the internal volume alone")
    void r12APhoneWithoutAnSdCardAnswersWithTheInternalVolumeAlone() throws Exception {
        final Bulk bulk = opened();
        phone.volumes.add(volume(StorageKind.INTERNAL, 1, 0));

        storage.read(request(5));

        final Storage answer = assertInstanceOf(Storage.class, bulk.next());
        assertEquals(1, answer.volumes.size());
        assertEquals(StorageKind.INTERNAL, answer.volumes.get(0).kind);
    }

    @Test
    @DisplayName("R12: a phone that cannot measure its storage answers with a failed request")
    void r12APhoneThatCannotMeasureItsStorageFailsTheRequest() throws Exception {
        final Bulk bulk = opened();
        phone.failure = new BulkRequests.Failure(ErrorCode.INTERNAL_ERROR,
                "the internal storage cannot be measured: no such file");

        storage.read(request(6));

        final RequestFailed failed = assertInstanceOf(RequestFailed.class, bulk.next());
        assertEquals(6, failed.requestId);
        assertEquals(ErrorCode.INTERNAL_ERROR, failed.code);
        assertTrue(failed.message.contains("cannot be measured"));
    }

    @Test
    @DisplayName("R12: an answer that names one volume twice fails instead of going out")
    void r12AnAnswerThatNamesOneVolumeTwiceFails() throws Exception {
        final Bulk bulk = opened();
        phone.volumes.add(volume(StorageKind.INTERNAL, 1, 0));
        phone.volumes.add(volume(StorageKind.INTERNAL, 2, 1));

        storage.read(request(7));

        final RequestFailed failed = assertInstanceOf(RequestFailed.class, bulk.next());
        assertEquals(7, failed.requestId);
        assertEquals(ErrorCode.INTERNAL_ERROR, failed.code);
    }

    @Test
    @DisplayName("R12: a storage request without a bulk channel is answered as unavailable")
    void r12AStorageRequestWithoutABulkChannelIsAnsweredAsUnavailable() throws Exception {
        storage.read(request(8));

        final RequestFailed failed = assertInstanceOf(RequestFailed.class,
                control.poll(WAIT_SECONDS, TimeUnit.SECONDS));
        assertEquals(8, failed.requestId);
        assertEquals(ErrorCode.CHANNEL_UNAVAILABLE, failed.code);
    }
}