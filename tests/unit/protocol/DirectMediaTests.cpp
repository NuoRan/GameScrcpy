#include "JsonVisitors.h"
#include "fakes/VideoShards.h"

#include <gs/protocol/DirectMedia.h>

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <vector>

using namespace gs::protocol;
using gs::protocol::testing::fromHex;
using gs::protocol::testing::toHex;
using nlohmann::json;

namespace {

json mediaVector()
{
    std::ifstream stream(std::filesystem::path(GS_PROTOCOL_VECTOR_DIR) / "direct" / "media.json", std::ios::binary);
    REQUIRE(stream);
    return json::parse(stream).at("vectors").at(0);
}

std::vector<std::vector<std::uint8_t>> datagramsOf(const json& list)
{
    std::vector<std::vector<std::uint8_t>> out;
    for (const json& hex : list) {
        out.push_back(fromHex(hex.get<std::string>()));
    }
    return out;
}

}

TEST_CASE("media channels open with an empty datagram (SPEC 10.5)")
{
    const json vector = mediaVector();
    for (const auto& [name, channel] : {std::pair{"video", kVideoChannel}, std::pair{"audio", kAudioChannel}}) {
        const auto bytes = fromHex(vector.at("open").at(name).get<std::string>());
        CHECK(bytes.size() == kDatagramHeaderSize);
        const auto header = decodeDatagramHeader(bytes);
        REQUIRE(header.has_value());
        CHECK(header->channel == channel);
        CHECK(header->connection == vector.at("connection").get<std::uint32_t>());
    }
    CHECK(vector.at("maxShardSize").get<std::size_t>() == kMaxShardSize);
}

TEST_CASE("\"closed\" and its acknowledgement are one byte 0 after the header (SPEC 10.5, ADR-0056)")
{
    const json vector = mediaVector();
    const auto connection = vector.at("connection").get<std::uint32_t>();
    for (const auto& [name, channel] : {std::pair{"video", kVideoChannel}, std::pair{"audio", kAudioChannel}}) {
        const auto bytes = fromHex(vector.at("closed").at(name).get<std::string>());
        const auto encoded = encodeMediaClosed(channel, connection);
        CHECK(toHex(encoded) == toHex(bytes));
        CHECK(isMediaClosed(bytes));
        auto other = bytes;
        other.back() = 1;
        CHECK_FALSE(isMediaClosed(other));
        CHECK_FALSE(isMediaClosed(fromHex(vector.at("open").at(name).get<std::string>())));
    }
}

TEST_CASE("video shards decode to their fields and put the packet back, with or without the lost ones (SPEC 10.5)")
{
    const json vector = mediaVector();
    for (const json& entry : vector.at("video")) {
        const auto name = entry.at("name").get<std::string>();
        CAPTURE(name);
        const auto packet = fromHex(entry.at("bytes").get<std::string>());
        const auto datagrams = datagramsOf(entry.at("datagrams"));
        const auto parity = entry.at("parity").get<std::vector<int>>();
        for (const auto& datagram : datagrams) {
            CHECK(datagram.size() <= kReliableDatagramLimit);
            const auto shard = decodeVideoShard(datagram);
            REQUIRE(shard.has_value());
            CHECK(shard->packet == entry.at("packet").get<std::uint32_t>());
            CHECK(shard->packetSize == packet.size());
            CHECK(shard->shardSize == entry.at("shardSize").get<std::uint16_t>());
            CHECK(shard->m == parity.at(shard->group));
        }

        VideoAssembler whole;
        for (const auto& datagram : datagrams) {
            whole.add(*decodeVideoShard(datagram));
        }
        auto delivered = whole.next();
        REQUIRE(delivered.has_value());
        CHECK(toHex(delivered->bytes) == entry.at("bytes").get<std::string>());
        CHECK(whole.stats().shardsRecovered == 0);

        for (const json& loss : entry.at("losses")) {
            const auto lost = loss.at("lost").get<std::vector<std::size_t>>();
            CAPTURE(loss.dump());
            VideoAssembler assembler;
            for (std::size_t i = 0; i < datagrams.size(); ++i) {
                if (std::ranges::find(lost, i) == lost.end()) {
                    assembler.add(*decodeVideoShard(datagrams[i]));
                }
            }
            const auto rebuilt = assembler.next();
            if (loss.at("recovered").get<bool>()) {
                REQUIRE(rebuilt.has_value());
                CHECK(toHex(rebuilt->bytes) == entry.at("bytes").get<std::string>());
            } else {
                CHECK_FALSE(rebuilt.has_value());
            }
        }
    }
}

TEST_CASE("ADR-0114: the shards of one packet complete it in any arrival order")
{
    const json vector = mediaVector();
    for (const json& entry : vector.at("video")) {
        const auto name = entry.at("name").get<std::string>();
        CAPTURE(name);
        const auto datagrams = datagramsOf(entry.at("datagrams"));
        const auto expected = entry.at("bytes").get<std::string>();
        std::vector<std::vector<std::uint8_t>> data;
        std::vector<std::vector<std::uint8_t>> parity;
        for (const auto& datagram : datagrams) {
            const auto shard = decodeVideoShard(datagram);
            REQUIRE(shard.has_value());
            if (shard->index < shard->k) {
                data.push_back(datagram);
            } else {
                parity.push_back(datagram);
            }
        }
        std::vector<std::vector<std::uint8_t>> parityFirst = parity;
        parityFirst.insert(parityFirst.end(), data.begin(), data.end());
        const std::vector<std::vector<std::uint8_t>> reversed(datagrams.rbegin(), datagrams.rend());
        const std::vector<std::vector<std::uint8_t>>* const orders[] = {&datagrams, &parityFirst, &reversed};
        for (const auto* order : orders) {
            VideoAssembler assembler;
            for (const auto& datagram : *order) {
                assembler.add(*decodeVideoShard(datagram));
            }
            const auto delivered = assembler.next();
            REQUIRE(delivered.has_value());
            CHECK(toHex(delivered->bytes) == expected);
            CHECK_FALSE(assembler.next().has_value());
            CHECK(assembler.stats().packetsLost == entry.at("packet").get<std::uint64_t>());
        }
    }
}

TEST_CASE("malformed media datagrams report the error the specification orders (SPEC 10.5, 10.6)")
{
    const json vector = mediaVector();
    for (const json& entry : vector.at("videoMalformed")) {
        CAPTURE(entry.at("name").get<std::string>());
        const auto shard = decodeVideoShard(fromHex(entry.at("hex").get<std::string>()));
        REQUIRE_FALSE(shard.has_value());
        CHECK(std::string(errorName(shard.error())) == entry.at("error").get<std::string>());
    }
    for (const json& entry : vector.at("audioMalformed")) {
        CAPTURE(entry.at("name").get<std::string>());
        const auto audio = decodeAudioDatagram(fromHex(entry.at("hex").get<std::string>()));
        REQUIRE_FALSE(audio.has_value());
        CHECK(std::string(errorName(audio.error())) == entry.at("error").get<std::string>());
    }
}

TEST_CASE("audio datagrams carry the previous packet, so one lost datagram costs nothing (SPEC 10.6)")
{
    const json vector = mediaVector();
    const auto packets = datagramsOf(vector.at("audio").at("packets"));
    const auto datagrams = datagramsOf(vector.at("audio").at("datagrams"));
    for (std::size_t i = 0; i < datagrams.size(); ++i) {
        const auto audio = decodeAudioDatagram(datagrams[i]);
        REQUIRE(audio.has_value());
        CHECK(audio->packet == i);
        CHECK(audio->count == (i == 0 ? 1 : 2));
        CHECK(toHex(audio->packets[0]) == toHex(packets[i]));
        if (i > 0) {
            CHECK(toHex(audio->packets[1]) == toHex(packets[i - 1]));
        }
    }
    const auto run = [&](std::vector<std::size_t> arriving) {
        AudioAssembler assembler;
        for (const std::size_t i : arriving) {
            assembler.add(*decodeAudioDatagram(datagrams[i]));
        }
        std::vector<std::pair<std::string, std::uint32_t>> out;
        while (auto delivered = assembler.next()) {
            out.emplace_back(toHex(delivered->bytes), delivered->lostBefore);
        }
        return out;
    };
    using Out = std::vector<std::pair<std::string, std::uint32_t>>;
    CHECK(run({0, 1, 2}) == Out{{toHex(packets[0]), 0}, {toHex(packets[1]), 0}, {toHex(packets[2]), 0}});
    CHECK(run({0, 2}) == Out{{toHex(packets[0]), 0}, {toHex(packets[1]), 0}, {toHex(packets[2]), 0}});
    CHECK(run({2}) == Out{{toHex(packets[1]), 1}, {toHex(packets[2]), 0}});
    CHECK(run({0, 2, 1}) == Out{{toHex(packets[0]), 0}, {toHex(packets[1]), 0}, {toHex(packets[2]), 0}});
}

TEST_CASE("ADR-0114: an assembler says whether a whole packet is ready before a reader asks for it")
{
    const std::vector<std::uint8_t> packet(5000, 0x5A);
    const auto shards = testing::videoShards(0, packet, 1000, 0);
    REQUIRE(shards.size() == 5);
    VideoAssembler video;
    CHECK_FALSE(video.hasDelivery());
    for (std::size_t i = 0; i + 1 < shards.size(); ++i) {
        video.add(*decodeVideoShard(shards[i]));
        CHECK_FALSE(video.hasDelivery());
    }
    video.add(*decodeVideoShard(shards.back()));
    CHECK(video.hasDelivery());
    REQUIRE(video.next().has_value());
    CHECK_FALSE(video.hasDelivery());

    const json vector = mediaVector();
    const auto datagrams = datagramsOf(vector.at("audio").at("datagrams"));
    AudioAssembler audio;
    CHECK_FALSE(audio.hasDelivery());
    audio.add(*decodeAudioDatagram(datagrams[0]));
    CHECK(audio.hasDelivery());
    REQUIRE(audio.next().has_value());
    CHECK_FALSE(audio.hasDelivery());
    audio.add(*decodeAudioDatagram(datagrams[0]));
    CHECK_FALSE(audio.hasDelivery());
    audio.add(*decodeAudioDatagram(datagrams[1]));
    CHECK(audio.hasDelivery());
}

TEST_CASE("parity arriving after its group is rebuilt is not lost; what never comes counts once a later packet is whole")
{
    const std::vector<std::uint8_t> first(2500, 0x11);
    const std::vector<std::uint8_t> second(800, 0x22);
    const auto a = testing::videoShards(0, first, 1000, 2);
    const auto b = testing::videoShards(1, second, 1000, 2);

    VideoAssembler whole;
    for (const auto* datagrams : {&a, &b}) {
        for (const auto& datagram : *datagrams) {
            whole.add(*decodeVideoShard(datagram));
        }
    }
    CHECK(whole.next().has_value());
    CHECK(whole.next().has_value());
    CHECK(whole.stats().shardsLost == 0);
    CHECK(whole.stats().shardsRecovered == 0);

    VideoAssembler lossy;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (i != 1 && i != 4) {
            lossy.add(*decodeVideoShard(a[i]));
        }
    }
    CHECK(lossy.next().has_value());
    CHECK(lossy.stats().shardsRecovered == 1);
    CHECK(lossy.stats().shardsLost == 0);
    lossy.add(*decodeVideoShard(b[0]));
    CHECK(lossy.next().has_value());
    CHECK(lossy.stats().shardsLost == 2);
}

TEST_CASE("under random shard loss every packet handed out is the one sent, and the rest are counted lost")
{
    std::mt19937 random(5);
    std::vector<std::vector<std::uint8_t>> sent;
    VideoAssembler assembler;
    std::size_t delivered = 0;
    std::uint64_t lostBefore = 0;
    bool intact = true;
    for (std::uint32_t number = 0; number < 300; ++number) {
        std::vector<std::uint8_t> packet(std::uniform_int_distribution<std::size_t>(20, 40'000)(random));
        for (auto& byte : packet) {
            byte = static_cast<std::uint8_t>(random());
        }
        auto datagrams = testing::videoShards(
            number, packet, static_cast<std::uint16_t>(std::min<std::size_t>(kMaxShardSize, 1 + packet.size() / 3)), 3);
        std::shuffle(datagrams.begin(), datagrams.end(), random);
        for (const auto& datagram : datagrams) {
            if (std::uniform_real_distribution<double>(0, 1)(random) >= 0.06) {
                assembler.add(*decodeVideoShard(datagram));
            }
        }
        sent.push_back(std::move(packet));
        while (auto out = assembler.next()) {
            lostBefore += out->lostBefore;
            const std::size_t at = delivered + lostBefore;
            intact = intact && at < sent.size() && out->bytes == sent[at];
            ++delivered;
        }
    }
    CHECK(intact);
    CHECK(delivered > 250);
    CHECK(delivered + lostBefore <= sent.size());
    CHECK(sent.size() - delivered - lostBefore <= VideoAssembler::kMaxPending);
    CHECK(assembler.stats().shardsRecovered > 0);
    CHECK(assembler.stats().packetsLost == lostBefore);
}

TEST_CASE("R11: only a group whose shards really rebuilt counts as recovered, and a rebuilt packet still reaches the decoder (SPEC 10.7)")
{
    VideoShard first;
    first.packet = 0;
    first.packetSize = 2000;
    first.shardSize = 1000;
    first.index = 0;
    first.k = 2;
    first.m = 1;
    const std::vector<std::uint8_t> bytes(1000, 0x41);
    first.bytes = bytes;

    VideoAssembler assembler;
    assembler.add(first);
    CHECK(assembler.stats().shardsRecovered == 0);
    VideoShard parity = first;
    parity.index = 2;
    assembler.add(parity);
    CHECK(assembler.stats().shardsRecovered == 1);
    CHECK(assembler.stats().shardsLost == 0);

    const auto rebuilt = assembler.next();
    REQUIRE(rebuilt.has_value());
    CHECK(rebuilt->bytes.size() == 2000);
    CHECK(rebuilt->bytes[0] == 0x41);
    CHECK(rebuilt->lostBefore == 0);

    VideoShard next = first;
    next.packet = 1;
    next.packetSize = 100;
    next.index = 0;
    next.k = 1;
    next.m = 0;
    assembler.add(next);
    const auto following = assembler.next();
    REQUIRE(following.has_value());
    CHECK(following->bytes.size() == 100);
    CHECK(assembler.stats().shardsRecovered == 1);
    CHECK(assembler.stats().shardsLost == 0);
    CHECK(assembler.stats().packetsLost == 0);
}

TEST_CASE("R11: an audio packet too large for one datagram travels as fixed 1179-byte fragments (SPEC 10.6, ADR-0135)")
{
    const json vector = mediaVector();
    const json audio = vector.at("audio");
    CHECK(audio.at("fragmentPayload").get<std::size_t>() == kAudioFragmentPayload);
    CHECK(audio.at("packetLimit").get<std::size_t>() == kAudioPacketLimit);
    CHECK(audio.at("wholePacketLimit").get<std::size_t>() ==
          kReliableDatagramLimit - kDatagramHeaderSize - kAudioHeaderSize - 2);
    CHECK(kAudioFragmentPayload == 1179);

    const json whole = audio.at("whole1185");
    const auto wholeDatagram = fromHex(whole.at("datagram").get<std::string>());
    const auto wholePacket = fromHex(whole.at("bytes").get<std::string>());
    CHECK(wholePacket.size() == kReliableDatagramLimit - kDatagramHeaderSize - kAudioHeaderSize - 2);
    const auto wholeDecoded = decodeAudioDatagram(wholeDatagram);
    REQUIRE(wholeDecoded.has_value());
    CHECK(wholeDecoded->packet == whole.at("packet").get<std::uint32_t>());
    CHECK(wholeDecoded->count == 1);
    CHECK(toHex(wholeDecoded->packets[0]) == whole.at("bytes").get<std::string>());
    CHECK_FALSE(decodeAudioFragment(wholeDatagram).has_value());

    for (const json& entry : audio.at("fragmentCases")) {
        CAPTURE(entry.at("name").get<std::string>());
        const auto packet = fromHex(entry.at("bytes").get<std::string>());
        const auto total = entry.at("total").get<std::size_t>();
        CHECK(packet.size() == total);
        std::vector<std::uint8_t> rebuilt(total, 0);
        std::size_t fragments = 0;
        for (const json& hex : entry.at("fragments")) {
            const auto datagram = fromHex(hex.get<std::string>());
            CHECK(datagram.size() <= kReliableDatagramLimit);
            const auto fragment = decodeAudioFragment(datagram);
            REQUIRE(fragment.has_value());
            CHECK(fragment->packet == entry.at("packet").get<std::uint32_t>());
            CHECK(fragment->total == total);
            CHECK(fragment->offset == fragments * kAudioFragmentPayload);
            CHECK(fragment->bytes.size() ==
                  std::min<std::size_t>(kAudioFragmentPayload, total - fragment->offset));
            std::ranges::copy(fragment->bytes, rebuilt.begin() + fragment->offset);
            ++fragments;
        }
        CHECK(fragments == entry.at("fragments").size());
        CHECK((total + kAudioFragmentPayload - 1) / kAudioFragmentPayload == fragments);
        CHECK(rebuilt == packet);
    }
    CHECK(audio.at("fragmentCases").at(0).at("fragments").size() == 2);
    CHECK(audio.at("fragmentCases").at(1).at("fragments").size() == 4);
    CHECK(audio.at("fragmentCases").at(2).at("fragments").size() == 56);
}

TEST_CASE("R11: malformed audio fragments report the error the specification orders (SPEC 10.6)")
{
    const json vector = mediaVector();
    for (const json& entry : vector.at("audioFragmentMalformed")) {
        CAPTURE(entry.at("name").get<std::string>());
        const auto fragment = decodeAudioFragment(fromHex(entry.at("hex").get<std::string>()));
        REQUIRE_FALSE(fragment.has_value());
        CHECK(std::string(errorName(fragment.error())) == entry.at("error").get<std::string>());
    }
}

TEST_CASE("R11: fragments arriving out of order and twice rebuild the packet byte for byte (ADR-0135)")
{
    std::vector<std::uint8_t> packet(3828);
    for (std::size_t i = 0; i < packet.size(); ++i) {
        packet[i] = static_cast<std::uint8_t>(i * 29 + 7);
    }
    std::array<AudioFragment, 4> fragments{};
    for (std::size_t i = 0; i < fragments.size(); ++i) {
        const std::size_t offset = i * kAudioFragmentPayload;
        const std::size_t size = std::min(kAudioFragmentPayload, packet.size() - offset);
        fragments[i] = AudioFragment{
            .packet = 0,
            .total = static_cast<std::uint32_t>(packet.size()),
            .offset = static_cast<std::uint32_t>(offset),
            .bytes = std::span<const std::uint8_t>(packet).subspan(offset, size),
        };
    }
    REQUIRE(fragments[3].bytes.size() == packet.size() - 3 * kAudioFragmentPayload);

    AudioFragmentAssembler assembler;
    AudioAssembler audio;
    for (const std::size_t i : std::array<std::size_t, 6>{2, 0, 3, 0, 1, 2}) {
        assembler.add(fragments[i], audio);
    }
    CHECK(audio.hasDelivery());
    const auto delivered = audio.next();
    REQUIRE(delivered.has_value());
    CHECK(delivered->bytes == packet);
    CHECK(delivered->lostBefore == 0);
    CHECK_FALSE(audio.hasDelivery());
}

TEST_CASE("R11: a missing fragment loses the whole packet and the next packet counts it (ADR-0135)")
{
    std::vector<std::uint8_t> first(60, 0x22);
    AudioAssembler audio;
    AudioDatagram beginning;
    beginning.packet = 0;
    beginning.count = 1;
    beginning.packets[0] = first;
    audio.add(beginning);
    REQUIRE(audio.hasDelivery());
    CHECK(audio.next().has_value());

    std::vector<std::uint8_t> split(1300, 0x77);
    AudioFragmentAssembler fragments;
    const AudioFragment zero{.packet = 1, .total = 1300, .offset = 0,
                             .bytes = std::span<const std::uint8_t>(split).first(kAudioFragmentPayload)};
    fragments.add(zero, audio);
    CHECK_FALSE(audio.hasDelivery());

    std::vector<std::uint8_t> third(90, 0x33);
    AudioDatagram next;
    next.packet = 2;
    next.count = 1;
    next.packets[0] = third;
    audio.add(next);
    CHECK(audio.hasDelivery());
    const auto delivered = audio.next();
    REQUIRE(delivered.has_value());
    CHECK(delivered->bytes == third);
    CHECK(delivered->lostBefore == 1);
    CHECK(audio.packetsLost() == 1);
}

TEST_CASE("R11: a fragment whose total disagrees with the first is dropped (ADR-0135)")
{
    const json vector = mediaVector();
    const json entry = vector.at("audio").at("fragmentCases").at(1);
    const auto packet = entry.at("packet").get<std::uint32_t>();
    const auto datagrams = datagramsOf(entry.at("fragments"));
    REQUIRE(datagrams.size() == 4);
    std::vector<std::uint8_t> other(400, 0x44);

    AudioFragmentAssembler fragments;
    AudioAssembler audio;
    fragments.add(*decodeAudioFragment(datagrams[0]), audio);
    const AudioFragment conflicting{.packet = packet, .total = static_cast<std::uint32_t>(other.size()), .offset = 0,
                                    .bytes = other};
    fragments.add(conflicting, audio);
    CHECK_FALSE(audio.hasDelivery());
    for (std::size_t i = 1; i < datagrams.size(); ++i) {
        fragments.add(*decodeAudioFragment(datagrams[i]), audio);
    }
    CHECK(audio.hasDelivery());
    const auto delivered = audio.next();
    REQUIRE(delivered.has_value());
    CHECK(delivered->bytes == fromHex(entry.at("bytes").get<std::string>()));
}

TEST_CASE("R11: at most eight packets wait for their fragments, the oldest goes first (ADR-0135)")
{
    AudioFragmentAssembler fragments;
    AudioAssembler audio;
    const std::vector<std::uint8_t> fragment(100, 0x55);
    for (std::uint32_t packet = 0; packet < 10; ++packet) {
        fragments.add(AudioFragment{.packet = packet, .total = 2000, .offset = 0, .bytes = fragment}, audio);
    }
    CHECK_FALSE(audio.hasDelivery());
    std::vector<std::uint8_t> whole(50, 0x66);
    const AudioFragment last{.packet = 10, .total = static_cast<std::uint32_t>(whole.size()), .offset = 0,
                             .bytes = whole};
    fragments.add(last, audio);
    CHECK(audio.hasDelivery());
    const auto delivered = audio.next();
    REQUIRE(delivered.has_value());
    CHECK(delivered->bytes == whole);
    CHECK(delivered->lostBefore == 10);
}
