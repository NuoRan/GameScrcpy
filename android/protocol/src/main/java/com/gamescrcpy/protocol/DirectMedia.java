package com.gamescrcpy.protocol;

import java.util.Arrays;
import java.util.function.IntBinaryOperator;

public final class DirectMedia {

    public static final int VIDEO_CHANNEL = 1;
    public static final int AUDIO_CHANNEL = 2;
    public static final int SHARD_HEADER_SIZE = 16;
    public static final int MAX_SHARD_SIZE = Reliable.DATAGRAM_LIMIT - Datagram.HEADER_SIZE - SHARD_HEADER_SIZE;
    public static final int SHARDS_PER_GROUP = 64;
    public static final int MAX_PACKET_SIZE = (16 << 20) + 20;
    public static final int AUDIO_HEADER_SIZE = 5;
    public static final int AUDIO_FRAGMENT_HEADER_SIZE = 8;
    public static final int AUDIO_FRAGMENT_PAYLOAD =
            Reliable.DATAGRAM_LIMIT - Datagram.HEADER_SIZE - AUDIO_HEADER_SIZE - AUDIO_FRAGMENT_HEADER_SIZE;
    public static final int MAX_WHOLE_AUDIO_PACKET_SIZE =
            Reliable.DATAGRAM_LIMIT - Datagram.HEADER_SIZE - AUDIO_HEADER_SIZE - 2;
    public static final int AUDIO_PACKET_LIMIT = Constants.MEDIA_HEADER_SIZE + Constants.AUDIO_PAYLOAD_LIMIT;
    public static final int CLOSED_SIZE = Datagram.HEADER_SIZE + 1;

    private DirectMedia() {
    }

    public static int recommendedShardSize(int packetSize) {
        final int count = (packetSize + MAX_SHARD_SIZE - 1) / MAX_SHARD_SIZE;
        return (packetSize + count - 1) / count;
    }

    public static int writeClosed(byte[] out, int channel, long connection) {
        Datagram.writeHeader(out, 0, channel, connection);
        out[Datagram.HEADER_SIZE] = 0;
        return CLOSED_SIZE;
    }

    public static boolean isClosed(byte[] data, int length) {
        return length == CLOSED_SIZE && data[Datagram.HEADER_SIZE] == 0;
    }

    public interface Sink {
        void send(byte[] datagram, int length);
    }

    public static final class VideoSlicer {
        static final int KEPT_GROUPS = 32;

        private final byte[] datagram = new byte[Reliable.DATAGRAM_LIMIT];
        private final byte[][] data = new byte[SHARDS_PER_GROUP][];
        private byte[][] code = new byte[0][];
        private byte[][][] parities = new byte[0][][];
        private int[] dataShards = new int[0];
        private int[] parityShards = new int[0];

        public void slice(long connection, long number, byte[] packet, int offset, int length, int shardSize,
                          IntBinaryOperator parity, Sink sink) {
            if (length < 1 || length > MAX_PACKET_SIZE || shardSize < 1 || shardSize > MAX_SHARD_SIZE) {
                throw new EncodeException(EncodeError.VALUE_OUT_OF_RANGE);
            }
            final int count = (length + shardSize - 1) / shardSize;
            final int groups = (count + SHARDS_PER_GROUP - 1) / SHARDS_PER_GROUP;
            prepareGroups(groups);
            for (int group = 0; group < groups; ++group) {
                final int k = Math.min(SHARDS_PER_GROUP, count - group * SHARDS_PER_GROUP);
                final int m = parity.applyAsInt(group, k);
                if (m < 0 || k + m > ReedSolomon.MAX_SHARDS) {
                    throw new EncodeException(EncodeError.VALUE_OUT_OF_RANGE);
                }
                dataShards[group] = k;
                parityShards[group] = m;
            }
            final int rows = groups == 1 ? dataShards[0] : SHARDS_PER_GROUP;
            for (int index = 0; index < rows; ++index) {
                for (int group = 0; group < groups; ++group) {
                    if (index < dataShards[group]) {
                        final int at = (group * SHARDS_PER_GROUP + index) * shardSize;
                        send(connection, number, length, shardSize, group, index, dataShards[group], parityShards[group],
                                packet, offset + at, Math.min(shardSize, length - at), sink);
                    }
                }
            }
            int parityRows = 0;
            for (int group = 0; group < groups; ++group) {
                final int k = dataShards[group];
                final int m = parityShards[group];
                parityRows = Math.max(parityRows, m);
                if (m == 0) {
                    continue;
                }
                final byte[][] groupParity = parityBuffers(group, m);
                if (code.length < k + m) {
                    code = new byte[k + m][];
                }
                final int first = group * SHARDS_PER_GROUP * shardSize;
                for (int i = 0; i < k; ++i) {
                    if (data[i] == null) {
                        data[i] = new byte[MAX_SHARD_SIZE];
                    }
                    final int at = first + i * shardSize;
                    final int size = Math.min(shardSize, length - at);
                    System.arraycopy(packet, offset + at, data[i], 0, size);
                    Arrays.fill(data[i], size, shardSize, (byte) 0);
                    code[i] = data[i];
                }
                System.arraycopy(groupParity, 0, code, k, m);
                new ReedSolomon(k, m).encode(code, shardSize);
            }
            for (int index = 0; index < parityRows; ++index) {
                for (int group = 0; group < groups; ++group) {
                    final int k = dataShards[group];
                    final int m = parityShards[group];
                    if (index < m) {
                        send(connection, number, length, shardSize, group, k + index, k, m, parities[group][index], 0,
                                shardSize, sink);
                    }
                }
            }
            for (int group = KEPT_GROUPS; group < groups; ++group) {
                parities[group] = null;
            }
        }

        private void prepareGroups(int groups) {
            if (parities.length < groups) {
                parities = Arrays.copyOf(parities, groups);
            }
            if (dataShards.length < groups) {
                dataShards = Arrays.copyOf(dataShards, groups);
                parityShards = Arrays.copyOf(parityShards, groups);
            }
        }

        private byte[][] parityBuffers(int group, int count) {
            byte[][] buffers = parities[group];
            if (buffers == null || buffers.length < count) {
                buffers = buffers == null ? new byte[count][] : Arrays.copyOf(buffers, count);
                parities[group] = buffers;
            }
            for (int i = 0; i < count; ++i) {
                if (buffers[i] == null) {
                    buffers[i] = new byte[MAX_SHARD_SIZE];
                }
            }
            return buffers;
        }

        private void send(long connection, long number, int packetSize, int shardSize, int group, int index, int k,
                          int m, byte[] bytes, int offset, int size, Sink sink) {
            Datagram.writeHeader(datagram, 0, VIDEO_CHANNEL, connection);
            final int at = Datagram.HEADER_SIZE;
            ByteOrder.writeU32(datagram, at, number);
            ByteOrder.writeU32(datagram, at + 4, packetSize);
            ByteOrder.writeU16(datagram, at + 8, shardSize);
            ByteOrder.writeU16(datagram, at + 10, group);
            ByteOrder.writeU8(datagram, at + 12, index);
            ByteOrder.writeU8(datagram, at + 13, k);
            ByteOrder.writeU8(datagram, at + 14, m);
            ByteOrder.writeU8(datagram, at + 15, 0);
            System.arraycopy(bytes, offset, datagram, at + SHARD_HEADER_SIZE, size);
            sink.send(datagram, at + SHARD_HEADER_SIZE + size);
        }
    }

    public static int writeAudio(byte[] out, long connection, long number, byte[] current, int currentLength,
                                 byte[] previous, int previousLength) {
        final int single = Datagram.HEADER_SIZE + AUDIO_HEADER_SIZE + 2 + currentLength;
        if (currentLength < 1 || currentLength > MAX_WHOLE_AUDIO_PACKET_SIZE) {
            throw new EncodeException(EncodeError.VALUE_OUT_OF_RANGE);
        }
        final boolean both = previous != null && number > 0 && single + 2 + previousLength <= Reliable.DATAGRAM_LIMIT;
        Datagram.writeHeader(out, 0, AUDIO_CHANNEL, connection);
        ByteOrder.writeU32(out, Datagram.HEADER_SIZE, number);
        ByteOrder.writeU8(out, Datagram.HEADER_SIZE + 4, both ? 2 : 1);
        int at = Datagram.HEADER_SIZE + AUDIO_HEADER_SIZE;
        ByteOrder.writeU16(out, at, currentLength);
        System.arraycopy(current, 0, out, at + 2, currentLength);
        at += 2 + currentLength;
        if (both) {
            ByteOrder.writeU16(out, at, previousLength);
            System.arraycopy(previous, 0, out, at + 2, previousLength);
            at += 2 + previousLength;
        }
        return at;
    }

    public static int writeAudioFragment(byte[] out, long connection, long number, int total, int offset,
                                         byte[] packet) {
        if (total < 1 || total > AUDIO_PACKET_LIMIT || offset < 0 || offset >= total
                || offset % AUDIO_FRAGMENT_PAYLOAD != 0) {
            throw new EncodeException(EncodeError.VALUE_OUT_OF_RANGE);
        }
        final int size = Math.min(AUDIO_FRAGMENT_PAYLOAD, total - offset);
        final int at = Datagram.HEADER_SIZE + AUDIO_HEADER_SIZE;
        Datagram.writeHeader(out, 0, AUDIO_CHANNEL, connection);
        ByteOrder.writeU32(out, Datagram.HEADER_SIZE, number);
        ByteOrder.writeU8(out, Datagram.HEADER_SIZE + 4, 0);
        ByteOrder.writeU32(out, at, total);
        ByteOrder.writeU32(out, at + 4, offset);
        System.arraycopy(packet, offset, out, at + AUDIO_FRAGMENT_HEADER_SIZE, size);
        return at + AUDIO_FRAGMENT_HEADER_SIZE + size;
    }

    public static final class VideoShard {
        public long packet;
        public int packetSize;
        public int shardSize;
        public int group;
        public int index;
        public int k;
        public int m;
        public int offset;
        public int size;
    }

    public static VideoShard decodeVideoShard(byte[] data, int length) {
        if (length < Datagram.HEADER_SIZE + SHARD_HEADER_SIZE) {
            throw new DecodeException(DecodeError.TRUNCATED);
        }
        final int at = Datagram.HEADER_SIZE;
        final VideoShard shard = new VideoShard();
        shard.packet = ByteOrder.readU32(data, at);
        final long packetSize = ByteOrder.readU32(data, at + 4);
        shard.shardSize = ByteOrder.readU16(data, at + 8);
        shard.group = ByteOrder.readU16(data, at + 10);
        shard.index = ByteOrder.readU8(data, at + 12);
        shard.k = ByteOrder.readU8(data, at + 13);
        shard.m = ByteOrder.readU8(data, at + 14);
        if (ByteOrder.readU8(data, at + 15) != 0) {
            throw new DecodeException(DecodeError.RESERVED_BITS_SET);
        }
        if (packetSize == 0 || packetSize > MAX_PACKET_SIZE || shard.shardSize == 0) {
            throw new DecodeException(DecodeError.OUT_OF_RANGE);
        }
        shard.packetSize = (int) packetSize;
        final long count = (packetSize + shard.shardSize - 1) / shard.shardSize;
        final long groups = (count + SHARDS_PER_GROUP - 1) / SHARDS_PER_GROUP;
        final long first = (long) shard.group * SHARDS_PER_GROUP;
        if (shard.group >= groups || shard.k != Math.min(SHARDS_PER_GROUP, count - first)
                || shard.k + shard.m > ReedSolomon.MAX_SHARDS || shard.index >= shard.k + shard.m) {
            throw new DecodeException(DecodeError.OUT_OF_RANGE);
        }
        final long expected = shard.index < shard.k
                ? Math.min(shard.shardSize, packetSize - (first + shard.index) * shard.shardSize) : shard.shardSize;
        final int size = length - at - SHARD_HEADER_SIZE;
        if (size < expected) {
            throw new DecodeException(DecodeError.TRUNCATED);
        }
        if (size > expected) {
            throw new DecodeException(DecodeError.TRAILING_BYTES);
        }
        shard.offset = at + SHARD_HEADER_SIZE;
        shard.size = size;
        return shard;
    }

    public static final class AudioDatagram {
        public long packet;
        public int count;
        public final int[] offsets = new int[2];
        public final int[] sizes = new int[2];
    }

    public static AudioDatagram decodeAudio(byte[] data, int length) {
        if (length < Datagram.HEADER_SIZE + AUDIO_HEADER_SIZE) {
            throw new DecodeException(DecodeError.TRUNCATED);
        }
        final AudioDatagram audio = new AudioDatagram();
        audio.packet = ByteOrder.readU32(data, Datagram.HEADER_SIZE);
        audio.count = ByteOrder.readU8(data, Datagram.HEADER_SIZE + 4);
        if ((audio.count != 1 && audio.count != 2) || (audio.count == 2 && audio.packet == 0)) {
            throw new DecodeException(DecodeError.OUT_OF_RANGE);
        }
        int at = Datagram.HEADER_SIZE + AUDIO_HEADER_SIZE;
        for (int i = 0; i < audio.count; ++i) {
            if (length - at < 2) {
                throw new DecodeException(DecodeError.TRUNCATED);
            }
            final int size = ByteOrder.readU16(data, at);
            if (size == 0) {
                throw new DecodeException(DecodeError.OUT_OF_RANGE);
            }
            if (length - at - 2 < size) {
                throw new DecodeException(DecodeError.TRUNCATED);
            }
            audio.offsets[i] = at + 2;
            audio.sizes[i] = size;
            at += 2 + size;
        }
        if (at != length) {
            throw new DecodeException(DecodeError.TRAILING_BYTES);
        }
        return audio;
    }

    public static final class AudioFragment {
        public long packet;
        public int total;
        public int offset;
        public int dataOffset;
        public int size;
    }

    public static AudioFragment decodeAudioFragment(byte[] data, int length) {
        if (length < Datagram.HEADER_SIZE + AUDIO_HEADER_SIZE) {
            throw new DecodeException(DecodeError.TRUNCATED);
        }
        final AudioFragment fragment = new AudioFragment();
        fragment.packet = ByteOrder.readU32(data, Datagram.HEADER_SIZE);
        if (ByteOrder.readU8(data, Datagram.HEADER_SIZE + 4) != 0) {
            throw new DecodeException(DecodeError.OUT_OF_RANGE);
        }
        if (length < Datagram.HEADER_SIZE + AUDIO_HEADER_SIZE + AUDIO_FRAGMENT_HEADER_SIZE) {
            throw new DecodeException(DecodeError.TRUNCATED);
        }
        final int at = Datagram.HEADER_SIZE + AUDIO_HEADER_SIZE;
        final long total = ByteOrder.readU32(data, at);
        final long offset = ByteOrder.readU32(data, at + 4);
        if (total == 0 || total > AUDIO_PACKET_LIMIT || offset >= total || offset % AUDIO_FRAGMENT_PAYLOAD != 0) {
            throw new DecodeException(DecodeError.OUT_OF_RANGE);
        }
        fragment.total = (int) total;
        fragment.offset = (int) offset;
        fragment.size = (int) Math.min(AUDIO_FRAGMENT_PAYLOAD, total - offset);
        final int size = length - at - AUDIO_FRAGMENT_HEADER_SIZE;
        if (size < fragment.size) {
            throw new DecodeException(DecodeError.TRUNCATED);
        }
        if (size > fragment.size) {
            throw new DecodeException(DecodeError.TRAILING_BYTES);
        }
        fragment.dataOffset = at + AUDIO_FRAGMENT_HEADER_SIZE;
        return fragment;
    }
}
