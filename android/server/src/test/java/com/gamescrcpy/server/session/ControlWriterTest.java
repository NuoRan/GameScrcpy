package com.gamescrcpy.server.session;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

import com.gamescrcpy.protocol.FrameContext;
import com.gamescrcpy.protocol.Message;
import com.gamescrcpy.protocol.Messages.Notice;
import com.gamescrcpy.protocol.Enums.ErrorCode;
import com.gamescrcpy.protocol.Enums.NoticeLevel;
import com.gamescrcpy.server.transport.FrameEndpoint;
import java.io.IOException;
import java.util.concurrent.atomic.AtomicInteger;
import org.junit.jupiter.api.Test;

class ControlWriterTest {

    private static final class Endpoint implements FrameEndpoint {
        final AtomicInteger writes = new AtomicInteger();
        final AtomicInteger closes = new AtomicInteger();
        volatile int breaksAfter;

        @Override
        public Message read(FrameContext context) throws IOException {
            throw new IOException("write only");
        }

        @Override
        public void write(Message message) throws IOException {
            if (writes.incrementAndGet() > breaksAfter) {
                throw new IOException("the pipe is gone");
            }
        }

        @Override
        public void setReadTimeout(int milliseconds) {
        }

        @Override
        public void close() {
            closes.incrementAndGet();
        }
    }

    private static Notice notice() {
        final Notice notice = new Notice();
        notice.level = NoticeLevel.ERROR;
        notice.code = ErrorCode.CHANNEL_UNAVAILABLE;
        notice.message = "hello";
        return notice;
    }

    @Test
    void r11AFailedWriteClosesTheSessionOnceAndLaterWritesAreDropped() {
        final Endpoint endpoint = new Endpoint();
        endpoint.breaksAfter = 1;
        final ControlWriter writer = new ControlWriter();
        writer.attach(endpoint);

        assertTrue(writer.write(notice()));
        assertFalse(writer.write(notice()));
        assertFalse(writer.connected());
        assertEquals(1, endpoint.closes.get());

        assertFalse(writer.write(notice()));
        assertEquals(1, endpoint.closes.get());
        assertEquals(2, endpoint.writes.get());
    }

    @Test
    void r11WithoutAnAttachedSessionNothingIsWritten() {
        final Endpoint endpoint = new Endpoint();
        endpoint.breaksAfter = Integer.MAX_VALUE;
        final ControlWriter writer = new ControlWriter();

        assertFalse(writer.write(notice()));
        assertFalse(writer.connected());
        assertEquals(0, endpoint.writes.get());

        writer.attach(endpoint);
        assertTrue(writer.write(notice()));
        writer.detach();
        assertFalse(writer.write(notice()));
        assertEquals(1, endpoint.writes.get());
    }
}