package com.gamescrcpy.protocol;

import static org.junit.jupiter.api.Assertions.assertArrayEquals;
import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Random;
import org.json.JSONArray;
import org.json.JSONObject;
import org.junit.jupiter.api.Test;

class DirectMediaTest {

    private static JSONObject vector() throws IOException {
        final Path directory = Path.of(System.getProperty("gs.protocol.vectorDir", "../../protocol/vectors"));
        final String text = Files.readString(directory.resolve("direct").resolve("media.json"), StandardCharsets.UTF_8);
        return new JSONObject(text).getJSONArray("vectors").getJSONObject(0);
    }

    @Test
    void mediaChannelsOpenWithAnEmptyDatagram() throws IOException {
        final JSONObject vector = vector();
        final long connection = vector.getLong("connection");
        final byte[] header = new byte[Datagram.HEADER_SIZE];
        Datagram.writeHeader(header, 0, DirectMedia.VIDEO_CHANNEL, connection);
        assertEquals(vector.getJSONObject("open").getString("video"), Json.toHex(header));
        Datagram.writeHeader(header, 0, DirectMedia.AUDIO_CHANNEL, connection);
        assertEquals(vector.getJSONObject("open").getString("audio"), Json.toHex(header));
        assertEquals(vector.getInt("maxShardSize"), DirectMedia.MAX_SHARD_SIZE);
    }

    @Test
    void closedAndItsAcknowledgementAreOneZeroByteAfterTheHeader() throws IOException {
        final JSONObject vector = vector();
        final long connection = vector.getLong("connection");
        final byte[] closed = new byte[DirectMedia.CLOSED_SIZE];
        for (String name : new String[] {"video", "audio"}) {
            final int channel = name.equals("video") ? DirectMedia.VIDEO_CHANNEL : DirectMedia.AUDIO_CHANNEL;
            assertEquals(DirectMedia.CLOSED_SIZE, DirectMedia.writeClosed(closed, channel, connection));
            assertEquals(vector.getJSONObject("closed").getString(name), Json.toHex(closed));
            assertTrue(DirectMedia.isClosed(closed, closed.length));
            closed[Datagram.HEADER_SIZE] = 1;
            assertFalse(DirectMedia.isClosed(closed, closed.length));
            assertFalse(DirectMedia.isClosed(closed, Datagram.HEADER_SIZE));
        }
    }

    @Test
    void theSlicerWritesEveryShardDatagramByteForByte() throws IOException {
        final JSONObject vector = vector();
        final long connection = vector.getLong("connection");
        final JSONArray video = vector.getJSONArray("video");
        final DirectMedia.VideoSlicer slicer = new DirectMedia.VideoSlicer();
        for (int c = 0; c < video.length(); ++c) {
            final JSONObject entry = video.getJSONObject(c);
            final String name = entry.getString("name");
            final byte[] packet = Json.fromHex(entry.getString("bytes"));
            final JSONArray parity = entry.getJSONArray("parity");
            final List<String> written = new ArrayList<>();
            slicer.slice(connection, entry.getLong("packet"), packet, 0, packet.length, entry.getInt("shardSize"),
                    (group, k) -> parity.getInt(group), (datagram, length) -> written.add(Json.toHex(datagram, 0, length)));
            final JSONArray expected = entry.getJSONArray("datagrams");
            assertEquals(expected.length(), written.size(), name);
            for (int i = 0; i < expected.length(); ++i) {
                assertEquals(expected.getString(i), written.get(i), name + " datagram " + i);
                final byte[] datagram = Json.fromHex(expected.getString(i));
                final DirectMedia.VideoShard shard = DirectMedia.decodeVideoShard(datagram, datagram.length);
                assertEquals(packet.length, shard.packetSize, name);
                assertEquals(parity.getInt(shard.group), shard.m, name);
            }
        }
        if (video.length() > 0) {
            final byte[] key = Json.fromHex(video.getJSONObject(0).getString("bytes"));
            assertEquals(video.getJSONObject(0).getInt("shardSize"), DirectMedia.recommendedShardSize(key.length));
        }
    }

    @Test
    void theSlicerSendsEveryDataShardBeforeAnyParityShardInterleavedAcrossGroups() {
        for (final int groups : new int[] {1, 2, 3}) {
            final int shardSize = 16;
            final int count = groups == 2 ? 70 : groups * 64;
            final int parity = 2;
            final byte[] packet = new byte[count * shardSize];
            new Random(groups).nextBytes(packet);
            final List<int[]> order = new ArrayList<>();
            final List<byte[]> shards = new ArrayList<>();
            new DirectMedia.VideoSlicer().slice(0, 0, packet, 0, packet.length, shardSize, (group, k) -> parity,
                    (datagram, length) -> {
                        final DirectMedia.VideoShard shard = DirectMedia.decodeVideoShard(datagram, length);
                        order.add(new int[] {shard.group, shard.index});
                        shards.add(Arrays.copyOfRange(datagram, shard.offset, shard.offset + shard.size));
                    });

            final List<int[]> expected = new ArrayList<>();
            for (int index = 0; index < DirectMedia.SHARDS_PER_GROUP; ++index) {
                for (int group = 0; group < groups; ++group) {
                    if (index < shardsInGroup(count, group)) {
                        expected.add(new int[] {group, index});
                    }
                }
            }
            for (int index = 0; index < parity; ++index) {
                for (int group = 0; group < groups; ++group) {
                    expected.add(new int[] {group, shardsInGroup(count, group) + index});
                }
            }
            assertEquals(expected.size(), order.size(), groups + " groups");
            for (int i = 0; i < expected.size(); ++i) {
                assertArrayEquals(expected.get(i), order.get(i), groups + " groups, datagram " + i);
            }

            final byte[] data = new byte[packet.length];
            int copied = 0;
            for (int i = 0; i < order.size(); ++i) {
                final int group = order.get(i)[0];
                final int index = order.get(i)[1];
                if (index < shardsInGroup(count, group)) {
                    final int at = (group * DirectMedia.SHARDS_PER_GROUP + index) * shardSize;
                    System.arraycopy(shards.get(i), 0, data, at, shards.get(i).length);
                    copied += shards.get(i).length;
                }
            }
            assertEquals(packet.length, copied, groups + " groups");
            assertArrayEquals(packet, data, groups + " groups");

            for (int group = 0; group < groups; ++group) {
                final int k = shardsInGroup(count, group);
                final byte[][] full = new byte[k + parity][shardSize];
                for (int i = 0; i < order.size(); ++i) {
                    if (order.get(i)[0] == group) {
                        System.arraycopy(shards.get(i), 0, full[order.get(i)[1]], 0, shards.get(i).length);
                    }
                }
                final byte[][] withParity = new byte[k + parity][];
                for (int i = 0; i < k + parity; ++i) {
                    withParity[i] = full[i].clone();
                }
                new ReedSolomon(k, parity).encode(withParity, shardSize);
                for (int i = 0; i < order.size(); ++i) {
                    if (order.get(i)[0] == group && order.get(i)[1] >= k) {
                        assertArrayEquals(withParity[order.get(i)[1]], full[order.get(i)[1]],
                                groups + " groups, group " + group + " parity " + (order.get(i)[1] - k));
                    }
                }
            }
        }
    }

    private static int shardsInGroup(int count, int group) {
        return Math.min(DirectMedia.SHARDS_PER_GROUP, count - group * DirectMedia.SHARDS_PER_GROUP);
    }

    @Test
    void audioDatagramsCarryThePreviousPacket() throws IOException {
        final JSONObject vector = vector();
        final long connection = vector.getLong("connection");
        final JSONObject audio = vector.getJSONObject("audio");
        final JSONArray packets = audio.getJSONArray("packets");
        final JSONArray datagrams = audio.getJSONArray("datagrams");
        final byte[] out = new byte[Reliable.DATAGRAM_LIMIT];
        for (int i = 0; i < datagrams.length(); ++i) {
            final byte[] current = Json.fromHex(packets.getString(i));
            final byte[] previous = i > 0 ? Json.fromHex(packets.getString(i - 1)) : null;
            final int length = DirectMedia.writeAudio(out, connection, i, current, current.length, previous,
                    previous == null ? 0 : previous.length);
            assertEquals(datagrams.getString(i), Json.toHex(out, 0, length), "datagram " + i);
            final DirectMedia.AudioDatagram decoded = DirectMedia.decodeAudio(out, length);
            assertEquals(i, decoded.packet);
            assertEquals(i == 0 ? 1 : 2, decoded.count);
        }
    }

    @Test
    void r11AnAudioPacketTooLargeForOneDatagramIsSplitIntoFixedFragments() throws IOException {
        final JSONObject vector = vector();
        final long connection = vector.getLong("connection");
        final JSONObject audio = vector.getJSONObject("audio");
        assertEquals(audio.getInt("fragmentPayload"), DirectMedia.AUDIO_FRAGMENT_PAYLOAD);
        assertEquals(audio.getInt("packetLimit"), DirectMedia.AUDIO_PACKET_LIMIT);
        assertEquals(audio.getInt("wholePacketLimit"), DirectMedia.MAX_WHOLE_AUDIO_PACKET_SIZE);

        final byte[] out = new byte[Reliable.DATAGRAM_LIMIT];
        final JSONObject whole = audio.getJSONObject("whole1185");
        final byte[] wholePacket = Json.fromHex(whole.getString("bytes"));
        assertEquals(DirectMedia.MAX_WHOLE_AUDIO_PACKET_SIZE, wholePacket.length);
        assertEquals(Reliable.DATAGRAM_LIMIT, DirectMedia.writeAudio(out, connection, whole.getLong("packet"),
                wholePacket, wholePacket.length, null, 0));
        assertEquals(whole.getString("datagram"), Json.toHex(out));
        final byte[] tooBig = new byte[DirectMedia.MAX_WHOLE_AUDIO_PACKET_SIZE + 1];
        final EncodeException error = assertThrows(EncodeException.class,
                () -> DirectMedia.writeAudio(out, connection, 0, tooBig, tooBig.length, null, 0));
        assertEquals(EncodeError.VALUE_OUT_OF_RANGE, error.error());

        final JSONArray cases = audio.getJSONArray("fragmentCases");
        for (int c = 0; c < cases.length(); ++c) {
            final JSONObject entry = cases.getJSONObject(c);
            final String name = entry.getString("name");
            final byte[] packet = Json.fromHex(entry.getString("bytes"));
            final int total = entry.getInt("total");
            assertEquals(packet.length, total, name);
            final JSONArray expected = entry.getJSONArray("fragments");
            final List<String> written = new ArrayList<>();
            for (int offset = 0; offset < total; offset += DirectMedia.AUDIO_FRAGMENT_PAYLOAD) {
                final int length = DirectMedia.writeAudioFragment(out, connection, entry.getLong("packet"), total,
                        offset, packet);
                written.add(Json.toHex(out, 0, length));
            }
            assertEquals(expected.length(), written.size(), name);
            for (int i = 0; i < expected.length(); ++i) {
                assertEquals(expected.getString(i), written.get(i), name + " fragment " + i);
                final byte[] datagram = Json.fromHex(expected.getString(i));
                assertTrue(datagram.length <= Reliable.DATAGRAM_LIMIT, name);
                final DirectMedia.AudioFragment fragment = DirectMedia.decodeAudioFragment(datagram, datagram.length);
                assertEquals(entry.getLong("packet"), fragment.packet, name);
                assertEquals(total, fragment.total, name);
                assertEquals(i * DirectMedia.AUDIO_FRAGMENT_PAYLOAD, fragment.offset, name);
                assertEquals(Math.min(DirectMedia.AUDIO_FRAGMENT_PAYLOAD, total - fragment.offset), fragment.size,
                        name);
                assertArrayEquals(Arrays.copyOfRange(packet, fragment.offset, fragment.offset + fragment.size),
                        Arrays.copyOfRange(datagram, fragment.dataOffset, datagram.length), name);
            }
        }
    }

    @Test
    void r11MalformedAudioFragmentsReportTheErrorTheSpecificationOrders() throws IOException {
        final JSONObject vector = vector();
        final JSONArray malformed = vector.getJSONArray("audioFragmentMalformed");
        for (int i = 0; i < malformed.length(); ++i) {
            final JSONObject entry = malformed.getJSONObject(i);
            final byte[] data = Json.fromHex(entry.getString("hex"));
            final DecodeException error = assertThrows(DecodeException.class,
                    () -> DirectMedia.decodeAudioFragment(data, data.length), entry.getString("name"));
            assertEquals(entry.getString("error"), error.error().specName(), entry.getString("name"));
        }
    }

    @Test
    void malformedMediaDatagramsReportTheErrorTheSpecificationOrders() throws IOException {
        final JSONObject vector = vector();
        final JSONArray video = vector.getJSONArray("videoMalformed");
        for (int i = 0; i < video.length(); ++i) {
            final JSONObject entry = video.getJSONObject(i);
            final byte[] data = Json.fromHex(entry.getString("hex"));
            final DecodeException error = assertThrows(DecodeException.class,
                    () -> DirectMedia.decodeVideoShard(data, data.length), entry.getString("name"));
            assertEquals(entry.getString("error"), error.error().specName(), entry.getString("name"));
        }
        final JSONArray audio = vector.getJSONArray("audioMalformed");
        for (int i = 0; i < audio.length(); ++i) {
            final JSONObject entry = audio.getJSONObject(i);
            final byte[] data = Json.fromHex(entry.getString("hex"));
            final DecodeException error = assertThrows(DecodeException.class,
                    () -> DirectMedia.decodeAudio(data, data.length), entry.getString("name"));
            assertEquals(entry.getString("error"), error.error().specName(), entry.getString("name"));
        }
    }
}
