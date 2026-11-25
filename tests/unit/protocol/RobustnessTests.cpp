#include "JsonVisitors.h"

#include <gs/protocol/Codec.h>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <random>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace gs::protocol;
using gs::protocol::testing::fromHex;

std::span<const std::uint8_t> asBytes(std::string_view text)
{
    return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

void decodeEverywhere(std::span<const std::uint8_t> bytes)
{
    for (const auto context :
         {FrameContext::Handshake, FrameContext::Control, FrameContext::Bulk, FrameContext::Companion}) {
        static_cast<void>(decodeToServerFrame(context, bytes));
        static_cast<void>(decodeToClientFrame(context, bytes));
    }
    static_cast<void>(decodeMediaPacket(MediaChannel::Video, bytes));
    static_cast<void>(decodeMediaPacket(MediaChannel::Audio, bytes));
}

}

TEST_CASE("decoders never read out of bounds on mutated or random input")
{
    std::mt19937 rng{20261001U};
    const std::vector<Bytes> seeds{
        fromHex("01010000000b000101000080008000ffff"),
        fromHex("8001000000164753435000010001020304050607080900010203040506"),
        fromHex("0103000000070005616263"),
        fromHex("02000001000000000000000000000000000000000000000e01043809600000000004380960"),
    };

    std::size_t decodes = 0;
    for (const Bytes& seed : seeds) {
        for (int round = 0; round < 500; ++round) {
            Bytes mutated = seed;
            switch (rng() % 3U) {
            case 0:
                if (!mutated.empty()) {
                    auto& byte = mutated[rng() % mutated.size()];
                    byte = static_cast<std::uint8_t>(byte ^ (1U << (rng() % 8U)));
                }
                break;
            case 1:
                mutated.resize(rng() % (mutated.size() + 1));
                break;
            default:
                mutated.insert(mutated.begin() + static_cast<std::ptrdiff_t>(rng() % (mutated.size() + 1)),
                               static_cast<std::uint8_t>(rng()));
                break;
            }
            decodeEverywhere(mutated);
            ++decodes;
        }
    }
    for (int round = 0; round < 2000; ++round) {
        Bytes noise(rng() % 64U);
        for (auto& byte : noise) {
            byte = static_cast<std::uint8_t>(rng());
        }
        decodeEverywhere(noise);
        ++decodes;
    }
    CHECK(decodes == 4000);
}

TEST_CASE("input messages encode into a caller-provided buffer without allocating")
{
    const TouchFrame frame{.videoSession = 7,
                           .points = {TouchPoint{.action = TouchAction::Move, .pointerId = 3,
                                                 .x = 100, .y = 200, .pressure = 0xFFFF}}};
    std::array<std::uint8_t, kFrameHeaderSize + 11> buffer{};
    const auto written = encodeFrameInto(frame, buffer);
    REQUIRE(written.has_value());
    CHECK(*written == buffer.size());
    CHECK(gs::protocol::testing::toHex(buffer) == "01010000000b0007010203006400c8ffff");

    std::array<std::uint8_t, kFrameHeaderSize + 10> tooSmall{};
    const auto rejected = encodeFrameInto(frame, tooSmall);
    REQUIRE_FALSE(rejected.has_value());
    CHECK(rejected.error() == EncodeError::BufferTooSmall);
}

TEST_CASE("the encoder refuses to produce frames the decoder would reject")
{
    SUBCASE("pointer id outside 0-31")
    {
        const auto result = encodeFrame(
            TouchFrame{.videoSession = 1, .points = {TouchPoint{.pointerId = 32}}});
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error() == EncodeError::ValueOutOfRange);
    }
    SUBCASE("touch frame without points")
    {
        const auto result = encodeFrame(TouchFrame{.videoSession = 1});
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error() == EncodeError::ValueOutOfRange);
    }
    SUBCASE("pointer repeated within one touch frame")
    {
        const auto result = encodeFrame(TouchFrame{
            .videoSession = 1,
            .points = {TouchPoint{.pointerId = 4},
                       TouchPoint{.action = TouchAction::Move, .pointerId = 4}}});
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error() == EncodeError::ValueOutOfRange);
    }
    SUBCASE("string longer than its limit")
    {
        const auto result = encodeFrame(ClientHello{.clientVersion = std::string(33, 'v')});
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error() == EncodeError::FieldTooLong);
    }
    SUBCASE("invalid UTF-8")
    {
        const auto result = encodeFrame(Text{.text = std::string("\xff\xfe")});
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error() == EncodeError::MalformedUtf8);
    }
    SUBCASE("reserved capability bits")
    {
        const auto result = encodeFrame(Welcome{.capabilities = 1U << 15U});
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error() == EncodeError::ValueOutOfRange);
    }
    SUBCASE("battery level that is neither 0-100 nor unknown")
    {
        const auto result = encodeFrame(DeviceStatus{.batteryPercent = 101});
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error() == EncodeError::ValueOutOfRange);
    }
    SUBCASE("CPU use that is neither 0-1000 nor unknown")
    {
        const auto result = encodeFrame(DeviceStatus{.cpuPermille = 1001});
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error() == EncodeError::ValueOutOfRange);
    }
    SUBCASE("status period outside 500-60000 ms")
    {
        const auto tooShort = encodeFrame(SubscribeStatus{.on = true, .periodMs = 499});
        REQUIRE_FALSE(tooShort.has_value());
        CHECK(tooShort.error() == EncodeError::ValueOutOfRange);
        const auto tooLong = encodeFrame(SubscribeStatus{.on = true, .periodMs = 60001});
        REQUIRE_FALSE(tooLong.has_value());
        CHECK(tooLong.error() == EncodeError::ValueOutOfRange);
    }
    SUBCASE("enumeration value outside the specification")
    {
        const auto result = encodeFrame(GetClipboard{.copyKey = static_cast<CopyKey>(9)});
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error() == EncodeError::ValueOutOfRange);
    }
    SUBCASE("list longer than its limit")
    {
        Welcome welcome;
        welcome.displays.resize(17);
        const auto result = encodeFrame(welcome);
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error() == EncodeError::FieldTooLong);
    }
    SUBCASE("media session 0 is reserved")
    {
        const auto result = encodeMediaFrame(MediaChannel::Video, 0, {.keyFrame = true}, 0, 0, {});
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error() == EncodeError::ValueOutOfRange);
    }
    SUBCASE("a repeated frame carries no payload")
    {
        const Bytes payload{0x00, 0x00, 0x00, 0x01, 0x41};
        const auto result = encodeMediaFrame(MediaChannel::Video, 1, {.discardable = true, .repeated = true}, 100,
                                             0, payload);
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error() == EncodeError::ValueOutOfRange);
    }
    SUBCASE("a repeated frame is never a key frame")
    {
        const auto result = encodeMediaFrame(MediaChannel::Video, 1,
                                             {.keyFrame = true, .discardable = true, .repeated = true}, 100, 0, {});
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error() == EncodeError::ValueOutOfRange);
    }
    SUBCASE("a repeated frame is always discardable")
    {
        const auto result = encodeMediaFrame(MediaChannel::Video, 1, {.repeated = true}, 100, 0, {});
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error() == EncodeError::ValueOutOfRange);
    }
    SUBCASE("a repeated frame has no encoding delay")
    {
        const auto result = encodeMediaFrame(MediaChannel::Video, 1, {.discardable = true, .repeated = true}, 100,
                                             7, {});
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error() == EncodeError::ValueOutOfRange);
    }
}

TEST_CASE("R12: a repeated frame round-trips as the fourth bit of the flags, and nothing else changes")
{
    const Bytes payload{};
    const auto encoded =
        encodeMediaFrame(MediaChannel::Video, 3, {.discardable = true, .repeated = true}, 100'000, 0, payload);
    REQUIRE(encoded.has_value());
    CHECK((*encoded)[0] == static_cast<std::uint8_t>(MediaKind::Frame));
    CHECK((*encoded)[1] == 0x06U);
    const auto decoded = decodeMediaPacket(MediaChannel::Video, *encoded);
    REQUIRE(decoded.has_value());
    CHECK(decoded->header.kind == MediaKind::Frame);
    CHECK(decoded->header.repeated);
    CHECK_FALSE(decoded->header.keyFrame);
    CHECK(decoded->header.discardable);
    CHECK(decoded->header.ptsUs == 100'000);
    CHECK(decoded->header.size == 0);
    CHECK(decoded->payload.empty());

    for (const std::uint8_t flags : {std::uint8_t{0x05}, std::uint8_t{0x07}, std::uint8_t{0x04}}) {
        CAPTURE(static_cast<int>(flags));
        std::array<std::uint8_t, kMediaHeaderSize> header{};
        header[0] = static_cast<std::uint8_t>(MediaKind::Frame);
        header[1] = flags;
        header[3] = 1;
        const auto refused = decodeMediaHeader(MediaChannel::Video, header);
        REQUIRE_FALSE(refused.has_value());
        CHECK(refused.error() == DecodeError::OutOfRange);
    }
    std::array<std::uint8_t, kMediaHeaderSize> onConfig{};
    onConfig[0] = static_cast<std::uint8_t>(MediaKind::Config);
    onConfig[1] = 0x04;
    onConfig[3] = 1;
    const auto wrongKind = decodeMediaHeader(MediaChannel::Video, onConfig);
    REQUIRE_FALSE(wrongKind.has_value());
    CHECK(wrongKind.error() == DecodeError::ReservedBitsSet);
}

TEST_CASE("frame headers can be validated before the payload arrives")
{
    const Bytes frame = fromHex("01010000000b000101000080008000ffff");
    const auto header = decodeFrameHeader(FrameContext::Control, Direction::ToServer,
                                          std::span<const std::uint8_t>(frame).first(kFrameHeaderSize));
    REQUIRE(header.has_value());
    CHECK(header->type == static_cast<std::uint16_t>(MessageType::TouchFrame));
    CHECK(header->length == 11);
}

TEST_CASE("the companion context admits its own messages and the keep-alive messages only")
{
    const auto allowed = [](FrameContext context, MessageType type) {
        return isAllowedIn(context, static_cast<std::uint16_t>(type));
    };
    CHECK(allowed(FrameContext::Companion, MessageType::CompanionHello));
    CHECK(allowed(FrameContext::Companion, MessageType::OverlayChanged));
    CHECK(allowed(FrameContext::Companion, MessageType::Ping));
    CHECK(allowed(FrameContext::Companion, MessageType::Pong));
    CHECK(allowed(FrameContext::Companion, MessageType::Goodbye));
    CHECK(allowed(FrameContext::Companion, MessageType::ServerGoodbye));
    CHECK_FALSE(allowed(FrameContext::Companion, MessageType::ReceiverReport));
    CHECK_FALSE(allowed(FrameContext::Companion, MessageType::Notice));
    CHECK_FALSE(allowed(FrameContext::Companion, MessageType::TouchFrame));
    CHECK_FALSE(allowed(FrameContext::Control, MessageType::CursorState));
    CHECK(allowed(FrameContext::Control, MessageType::Ping));
    CHECK(payloadLimit(FrameContext::Companion) == 16U * 1024U);

    const auto tooLong = encodeFrame(CompanionHello{.token = Bytes(kCompanionTokenSize + 1, 0)});
    REQUIRE_FALSE(tooLong.has_value());
    CHECK(tooLong.error() == EncodeError::FieldTooLong);
}

TEST_CASE("a phone status starts out unknown in every item and travels on the control channel")
{
    const auto unknown = encodeFrame(DeviceStatus{});
    REQUIRE(unknown.has_value());
    CHECK(gs::protocol::testing::toHex(*unknown) == "830500000006ff008000ffff");
    const auto decoded = decodeToClientFrame(FrameContext::Control, *unknown);
    REQUIRE(decoded.has_value());
    const auto* status = std::get_if<DeviceStatus>(&*decoded);
    REQUIRE(status != nullptr);
    CHECK(status->batteryPercent == DeviceStatus::kUnknownBattery);
    CHECK_FALSE(status->charging);
    CHECK(status->temperatureDeciC == DeviceStatus::kUnknownTemperature);
    CHECK(status->cpuPermille == DeviceStatus::kUnknownCpu);

    CHECK(isAllowedIn(FrameContext::Control, static_cast<std::uint16_t>(MessageType::SubscribeStatus)));
    CHECK(isAllowedIn(FrameContext::Control, static_cast<std::uint16_t>(MessageType::DeviceStatus)));
    CHECK_FALSE(isAllowedIn(FrameContext::Companion, static_cast<std::uint16_t>(MessageType::DeviceStatus)));
    CHECK((Welcome::kCapabilityMask & Welcome::kDeviceStatus) != 0U);
    CHECK((Welcome::kCapabilityMask & Welcome::kScreenState) != 0U);
    CHECK((Welcome::kCapabilityMask & Welcome::kInput) != 0U);
    CHECK_EQ(Welcome::kInput, 1U << 14);
    CHECK(isAllowedIn(FrameContext::Control, static_cast<std::uint16_t>(MessageType::ScreenState)));
    CHECK_FALSE(isAllowedIn(FrameContext::Bulk, static_cast<std::uint16_t>(MessageType::ScreenState)));
}

TEST_CASE("R11: a request that arrives without a bulk channel is answered on the control channel")
{
    const auto allowed = [](FrameContext context, MessageType type) {
        return isAllowedIn(context, static_cast<std::uint16_t>(type));
    };
    CHECK(allowed(FrameContext::Control, MessageType::RequestFailed));
    CHECK(allowed(FrameContext::Bulk, MessageType::RequestFailed));
    CHECK_FALSE(allowed(FrameContext::Companion, MessageType::RequestFailed));
    CHECK_FALSE(allowed(FrameContext::Handshake, MessageType::RequestFailed));

    RequestFailed failed;
    failed.requestId = 7;
    failed.code = ErrorCode::ChannelUnavailable;
    failed.message = "the bulk channel is not open";
    const auto frame = encodeFrame(failed);
    REQUIRE(frame.has_value());
    const auto decoded = decodeToClientFrame(FrameContext::Control, *frame);
    REQUIRE(decoded.has_value());
    const auto* answered = std::get_if<RequestFailed>(&*decoded);
    REQUIRE(answered != nullptr);
    CHECK(answered->requestId == 7);
    CHECK(answered->code == ErrorCode::ChannelUnavailable);
    CHECK(answered->message == "the bulk channel is not open");
}

TEST_CASE("R12: storage carries the internal volume and the SD card, each kind at most once")
{
    const auto allowed = [](FrameContext context, MessageType type) {
        return isAllowedIn(context, static_cast<std::uint16_t>(type));
    };
    CHECK(allowed(FrameContext::Control, MessageType::RequestStorage));
    CHECK(allowed(FrameContext::Bulk, MessageType::Storage));
    CHECK_FALSE(allowed(FrameContext::Control, MessageType::Storage));
    CHECK_FALSE(allowed(FrameContext::Bulk, MessageType::RequestStorage));
    CHECK_EQ(Welcome::kStorage, 1U << 15);
    CHECK((Welcome::kCapabilityMask & Welcome::kStorage) != 0U);
    CHECK_EQ(Welcome::kCapabilityMask, 0xFFFFU);

    RequestStorage request;
    request.requestId = 5;
    const auto askFrame = encodeFrame(request);
    REQUIRE(askFrame.has_value());
    const auto asked = decodeToServerFrame(FrameContext::Control, *askFrame);
    REQUIRE(asked.has_value());
    const auto* ask = std::get_if<RequestStorage>(&*asked);
    REQUIRE(ask != nullptr);
    CHECK(ask->requestId == 5);

    Storage storage;
    storage.requestId = 1;
    storage.volumes.push_back({StorageKind::Internal, 255'443'812'352ULL, 103'079'215'104ULL});
    storage.volumes.push_back({StorageKind::Removable, 1, 0});
    const auto frame = encodeFrame(storage);
    REQUIRE(frame.has_value());
    const auto decoded = decodeToClientFrame(FrameContext::Bulk, *frame);
    REQUIRE(decoded.has_value());
    const auto* read = std::get_if<Storage>(&*decoded);
    REQUIRE(read != nullptr);
    CHECK(*read == storage);

    Storage twice;
    twice.volumes.push_back({StorageKind::Internal, 1, 0});
    twice.volumes.push_back({StorageKind::Internal, 2, 1});
    const auto refused = encodeFrame(twice);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error() == EncodeError::ValueOutOfRange);

    Storage three;
    three.volumes.push_back({StorageKind::Internal, 1, 0});
    three.volumes.push_back({StorageKind::Removable, 1, 0});
    three.volumes.push_back({StorageKind::Removable, 2, 1});
    const auto tooMany = encodeFrame(three);
    REQUIRE_FALSE(tooMany.has_value());
    CHECK(tooMany.error() == EncodeError::FieldTooLong);

    const auto unknownKind = decodeToClientFrame(
        FrameContext::Bulk,
        std::vector<std::uint8_t>{0x85, 0x05, 0x00, 0x00, 0x00, 0x16, 0x00, 0x00, 0x00, 0x01, 0x01, 0x02,
                                  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,
                                  0x00, 0x00, 0x00, 0x00});
    REQUIRE_FALSE(unknownKind.has_value());
    CHECK(unknownKind.error() == DecodeError::InvalidEnum);
}

TEST_CASE("the companion's typing and key hint messages stay in their context and within their limits (ADR-0104)")
{
    const auto allowed = [](FrameContext context, MessageType type) {
        return isAllowedIn(context, static_cast<std::uint16_t>(type));
    };
    for (const MessageType type : {MessageType::CommitText, MessageType::EditorAction, MessageType::KeyHintLayout,
                                   MessageType::KeyHintState, MessageType::InputBoxChanged}) {
        CHECK(allowed(FrameContext::Companion, type));
        CHECK_FALSE(allowed(FrameContext::Control, type));
    }

    KeyHintLayout full;
    full.hints.resize(kMaxKeyHints, KeyHint{.shape = KeyHintShape::Key, .label = std::string(kMaxKeyHintLabel, 'k')});
    const auto encoded = encodeFrame(full);
    REQUIRE(encoded.has_value());
    CHECK(encoded->size() <= kFrameHeaderSize + kCompanionPayloadLimit);
    full.hints.push_back({});
    const auto tooMany = encodeFrame(full);
    REQUIRE_FALSE(tooMany.has_value());
    CHECK(tooMany.error() == EncodeError::FieldTooLong);

    const KeyHintLayout longLabel{.hints = {KeyHint{.label = std::string(kMaxKeyHintLabel + 1, 'x')}}};
    const auto labelled = encodeFrame(longLabel);
    REQUIRE_FALSE(labelled.has_value());
    CHECK(labelled.error() == EncodeError::FieldTooLong);
    const auto opaque = encodeFrame(KeyHintState{.shown = true, .opacity = 101});
    REQUIRE_FALSE(opaque.has_value());
    CHECK(opaque.error() == EncodeError::ValueOutOfRange);
    const auto wordy = encodeFrame(CommitText{.text = std::string(kCompanionTextLimit + 1, 'a')});
    REQUIRE_FALSE(wordy.has_value());
    CHECK(wordy.error() == EncodeError::FieldTooLong);
    CHECK(encodeFrame(CommitText{.text = std::string(kCompanionTextLimit, 'a')}).has_value());
}

TEST_CASE("the companion's screenshot messages stay in their context and within their limits (ADR-0105)")
{
    const auto allowed = [](FrameContext context, MessageType type) {
        return isAllowedIn(context, static_cast<std::uint16_t>(type));
    };
    for (const MessageType type :
         {MessageType::ScreenshotRequest, MessageType::ScreenshotChunk, MessageType::ScreenshotFailed}) {
        CHECK(allowed(FrameContext::Companion, type));
        CHECK_FALSE(allowed(FrameContext::Control, type));
        CHECK_FALSE(allowed(FrameContext::Bulk, type));
    }
    const std::size_t chunks = kMaxScreenshotChunks;
    CHECK((chunks - 1) * kMaxScreenshotChunk < kMaxScreenshotBytes);
    CHECK(kMaxScreenshotBytes <= chunks * kMaxScreenshotChunk);

    const ScreenshotRequest request;
    CHECK(request.maxSide == 0);
    CHECK(request.quality == kDefaultScreenshotQuality);
    CHECK(kDefaultScreenshotQuality == 90);
    CHECK(kDefaultScreenshotSide == 1920);

    const ScreenshotChunk last{.requestId = 9,
                               .index = static_cast<std::uint16_t>(kMaxScreenshotChunks - 1),
                               .total = kMaxScreenshotChunks,
                               .data = Bytes(kMaxScreenshotChunk, 0xAB)};
    const auto encoded = encodeFrame(last);
    REQUIRE(encoded.has_value());
    CHECK(encoded->size() <= kFrameHeaderSize + kCompanionPayloadLimit);
    const auto decoded = decodeToClientFrame(FrameContext::Companion, *encoded);
    REQUIRE(decoded.has_value());
    const auto* chunk = std::get_if<ScreenshotChunk>(&*decoded);
    REQUIRE(chunk != nullptr);
    CHECK(*chunk == last);

    const auto beyond = encodeFrame(ScreenshotChunk{.requestId = 1, .index = 3, .total = 3, .data = Bytes(1, 0)});
    REQUIRE_FALSE(beyond.has_value());
    CHECK(beyond.error() == EncodeError::ValueOutOfRange);
    const auto none = encodeFrame(ScreenshotChunk{.requestId = 1, .index = 0, .total = 0, .data = Bytes(1, 0)});
    REQUIRE_FALSE(none.has_value());
    CHECK(none.error() == EncodeError::ValueOutOfRange);
    const auto many = encodeFrame(ScreenshotChunk{.requestId = 1,
                                                  .index = 0,
                                                  .total = static_cast<std::uint16_t>(kMaxScreenshotChunks + 1),
                                                  .data = Bytes(1, 0)});
    REQUIRE_FALSE(many.has_value());
    CHECK(many.error() == EncodeError::ValueOutOfRange);
    const auto oversize =
        encodeFrame(ScreenshotChunk{.requestId = 1, .index = 0, .total = 1, .data = Bytes(kMaxScreenshotChunk + 1, 0)});
    REQUIRE_FALSE(oversize.has_value());
    CHECK(oversize.error() == EncodeError::FieldTooLong);

    const auto dull = encodeFrame(ScreenshotRequest{.requestId = 1, .maxSide = 0, .quality = 0});
    REQUIRE_FALSE(dull.has_value());
    CHECK(dull.error() == EncodeError::ValueOutOfRange);
    const auto sharp = encodeFrame(ScreenshotRequest{.requestId = 1, .maxSide = 0, .quality = 101});
    REQUIRE_FALSE(sharp.has_value());
    CHECK(sharp.error() == EncodeError::ValueOutOfRange);

    const auto wordy = encodeFrame(
        ScreenshotFailed{.requestId = 1, .reason = ScreenshotProblem::Error, .message = std::string(1025, 'x')});
    REQUIRE_FALSE(wordy.has_value());
    CHECK(wordy.error() == EncodeError::FieldTooLong);
    const auto strange =
        encodeFrame(ScreenshotFailed{.requestId = 1, .reason = static_cast<ScreenshotProblem>(4), .message = {}});
    REQUIRE_FALSE(strange.has_value());
    CHECK(strange.error() == EncodeError::ValueOutOfRange);
    CHECK(enumName(ScreenshotProblem::Refused) == "refused");
}

TEST_CASE("R11: the reason an overlay cannot be added is a version 3 message from the phone on the companion link")
{
    const auto type = static_cast<std::uint16_t>(MessageType::OverlayProblem);
    CHECK(isAllowedIn(FrameContext::Companion, type));
    CHECK_FALSE(isAllowedIn(FrameContext::Control, type));
    CHECK_FALSE(isAllowedIn(FrameContext::Handshake, type));
    CHECK(directionOf(type) == Direction::ToClient);
    CHECK(enumName(OverlayStatus::Failed) == "failed");
}

TEST_CASE("ADR-0112: the companion's settings snapshot and setting change stay in their context and within their "
          "ranges")
{
    const auto allowed = [](FrameContext context, MessageType type) {
        return isAllowedIn(context, static_cast<std::uint16_t>(type));
    };
    for (const MessageType type : {MessageType::CompanionSettings, MessageType::CompanionSettingChange}) {
        CHECK(allowed(FrameContext::Companion, type));
        CHECK_FALSE(allowed(FrameContext::Control, type));
        CHECK_FALSE(allowed(FrameContext::Handshake, type));
    }
    CHECK(directionOf(static_cast<std::uint16_t>(MessageType::CompanionSettings)) == Direction::ToServer);
    CHECK(directionOf(static_cast<std::uint16_t>(MessageType::CompanionSettingChange)) == Direction::ToClient);
    CHECK(kCompanionVersion == 4);
    CHECK(CompanionHello{}.version == 4);

    const CompanionSettings defaults;
    CHECK(defaults.hintOpacity == kDefaultPhoneHintOpacity);
    CHECK(defaults.ime);
    CHECK(defaults.autoConnect);
    CHECK_FALSE(defaults.cursor);
    CHECK_FALSE(defaults.hints);

    CompanionSettings longest;
    longest.name = std::string(kMaxComputerName, 'n');
    longest.accent = kAccentMask;
    longest.applied = 0xFFFFFFFFU;
    const auto encoded = encodeFrame(longest);
    REQUIRE(encoded.has_value());
    const auto decoded = decodeToServerFrame(FrameContext::Companion, *encoded);
    REQUIRE(decoded.has_value());
    const auto* settings = std::get_if<CompanionSettings>(&*decoded);
    REQUIRE(settings != nullptr);
    CHECK(*settings == longest);

    CompanionSettings named = longest;
    named.name.push_back('n');
    const auto wordy = encodeFrame(named);
    REQUIRE_FALSE(wordy.has_value());
    CHECK(wordy.error() == EncodeError::FieldTooLong);
    CompanionSettings tinted = longest;
    tinted.accent = 0x01FF6B3DU;
    const auto colored = encodeFrame(tinted);
    REQUIRE_FALSE(colored.has_value());
    CHECK(colored.error() == EncodeError::ValueOutOfRange);
    for (const std::uint8_t opacity : {std::uint8_t{9}, std::uint8_t{101}}) {
        CompanionSettings faint = longest;
        faint.hintOpacity = opacity;
        const auto shown = encodeFrame(faint);
        REQUIRE_FALSE(shown.has_value());
        CHECK(shown.error() == EncodeError::ValueOutOfRange);
    }

    CHECK(encodeFrame(CompanionSettingChange{.change = 1, .item = CompanionItem::Cursor, .value = 1}).has_value());
    CHECK(encodeFrame(CompanionSettingChange{.change = 1, .item = CompanionItem::HintOpacity, .value = 10})
              .has_value());
    CHECK(encodeFrame(CompanionSettingChange{.change = 1, .item = CompanionItem::CursorSize, .value = 2})
              .has_value());
    CHECK(encodeFrame(CompanionSettingChange{.change = 1, .item = CompanionItem::CursorStyle, .value = 1})
              .has_value());
    CHECK(encodeFrame(CompanionSettingChange{.change = 1, .item = CompanionItem::HintBar, .value = 1}).has_value());
    for (const CompanionSettingChange& wrong :
         {CompanionSettingChange{.change = 0, .item = CompanionItem::Cursor, .value = 1},
          CompanionSettingChange{.change = 1, .item = CompanionItem::Ime, .value = 2},
          CompanionSettingChange{.change = 1, .item = CompanionItem::AutoConnect, .value = 60},
          CompanionSettingChange{.change = 1, .item = CompanionItem::HintOpacity, .value = 9},
          CompanionSettingChange{.change = 1, .item = CompanionItem::HintOpacity, .value = 101},
          CompanionSettingChange{.change = 1, .item = CompanionItem::CursorSize, .value = 3},
          CompanionSettingChange{.change = 1, .item = CompanionItem::CursorStyle, .value = 2},
          CompanionSettingChange{.change = 1, .item = CompanionItem::HintBar, .value = 2},
          CompanionSettingChange{.change = 1, .item = static_cast<CompanionItem>(8), .value = 1}}) {
        const auto refused = encodeFrame(wrong);
        REQUIRE_FALSE(refused.has_value());
        CHECK(refused.error() == EncodeError::ValueOutOfRange);
    }
    CHECK(enumName(CompanionItem::HintOpacity) == "hintOpacity");
    CHECK(enumName(CompanionItem::HintBar) == "hintBar");
    CHECK(enumName(CursorSize::Large) == "large");
    CHECK(enumName(CursorStyle::Dot) == "dot");
    CHECK(enumName(HintBar::Top) == "top");
    CHECK(enumName(ComputerLink::Lan) == "lan");
}

TEST_CASE("UTF-8 validation is strict")
{
    CHECK(isValidUtf8(asBytes("plain ascii")));
    CHECK(isValidUtf8(asBytes("\xe4\xbd\xa0\xe5\xa5\xbd")));
    CHECK(isValidUtf8(asBytes("\xf0\x9f\x8e\xae")));
    CHECK(isValidUtf8(asBytes("\xf4\x8f\xbf\xbf")));
    CHECK_FALSE(isValidUtf8(asBytes("\xc0\xaf")));
    CHECK_FALSE(isValidUtf8(asBytes("\xe0\x80\xaf")));
    CHECK_FALSE(isValidUtf8(asBytes("\xed\xa0\x80")));
    CHECK_FALSE(isValidUtf8(asBytes("\xf4\x90\x80\x80")));
    CHECK_FALSE(isValidUtf8(asBytes("\xe4\xbd")));
    CHECK_FALSE(isValidUtf8(asBytes("\x80")));
    CHECK_FALSE(isValidUtf8(asBytes("\xf8\x88\x80\x80\x80")));
}

TEST_CASE("R10: the picture priority message is one byte on the control channel and an unknown level is refused")
{
    for (const VideoPriority priority : {VideoPriority::Balanced, VideoPriority::Quality, VideoPriority::Latency}) {
        const SetVideoPriority message{.priority = priority};
        const auto frame = encodeFrame(message);
        REQUIRE(frame.has_value());
        CHECK(frame->size() == kFrameHeaderSize + 1);
        const auto decoded = decodeToServerFrame(FrameContext::Control, *frame);
        REQUIRE(decoded.has_value());
        REQUIRE(std::holds_alternative<SetVideoPriority>(*decoded));
        CHECK(std::get<SetVideoPriority>(*decoded).priority == priority);
    }

    const Bytes unknown{0x02, 0x06, 0x00, 0x00, 0x00, 0x01, 0x03};
    const auto refused = decodeToServerFrame(FrameContext::Control, unknown);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error() == DecodeError::InvalidEnum);

    const SetVideoPriority remote{.priority = VideoPriority::Latency};
    const auto onBulk = encodeFrame(remote);
    REQUIRE(onBulk.has_value());
    CHECK_FALSE(decodeToServerFrame(FrameContext::Bulk, *onBulk).has_value());
}

TEST_CASE("R12: a notice names a part that cannot be used on this phone apart from an operation that failed")
{
    const std::array<std::pair<NoticeTopic, std::string_view>, 13> parts{{
        {NoticeTopic::PartClipboard, "partClipboard"},
        {NoticeTopic::PartScreenPower, "partScreenPower"},
        {NoticeTopic::PartScreenState, "partScreenState"},
        {NoticeTopic::PartOrientationLock, "partOrientationLock"},
        {NoticeTopic::PartSettings, "partSettings"},
        {NoticeTopic::PartShowTouches, "partShowTouches"},
        {NoticeTopic::PartStayAwake, "partStayAwake"},
        {NoticeTopic::PartForegroundApp, "partForegroundApp"},
        {NoticeTopic::PartApps, "partApps"},
        {NoticeTopic::PartScreenshots, "partScreenshots"},
        {NoticeTopic::PartBattery, "partBattery"},
        {NoticeTopic::PartDisplay, "partDisplay"},
        {NoticeTopic::PartSystemPanel, "partSystemPanel"},
    }};
    CHECK(static_cast<std::uint8_t>(NoticeTopic::Video) == 11);
    CHECK(static_cast<std::uint8_t>(parts.front().first) == 12);
    CHECK(static_cast<std::uint8_t>(parts.back().first) == 24);
    for (const auto& [topic, name] : parts) {
        CAPTURE(static_cast<int>(topic));
        CHECK(enumName(topic) == name);
        const Notice sent{.level = NoticeLevel::Warning,
                          .code = ErrorCode::PermissionDenied,
                          .topic = topic,
                          .message = "the part cannot be used"};
        const auto frame = encodeFrame(sent);
        REQUIRE(frame.has_value());
        CHECK(frame->size() == kFrameHeaderSize + 1 + 2 + 1 + 2 + sent.message.size());
        const auto decoded = decodeToClientFrame(FrameContext::Control, *frame);
        REQUIRE(decoded.has_value());
        const auto* got = std::get_if<Notice>(&*decoded);
        REQUIRE(got != nullptr);
        CHECK(got->topic == topic);
        CHECK(*got == sent);
    }

    const Notice beyond{.level = NoticeLevel::Warning,
                        .code = ErrorCode::PermissionDenied,
                        .topic = static_cast<NoticeTopic>(25),
                        .message = "no such part"};
    const auto refused = encodeFrame(beyond);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error() == EncodeError::ValueOutOfRange);
}

TEST_CASE("R12: the sound message names its source and whether the phone keeps playing")
{
    for (const auto& [source, microphone] : {std::pair{AudioSource::System, false},
                                             std::pair{AudioSource::Microphone, true}}) {
        const ConfigureAudio message{.enabled = true, .bitrate = 128'000, .source = source, .dup = microphone};
        const auto frame = encodeFrame(message);
        REQUIRE(frame.has_value());
        CHECK(frame->size() == kFrameHeaderSize + 7);
        const auto decoded = decodeToServerFrame(FrameContext::Control, *frame);
        REQUIRE(decoded.has_value());
        REQUIRE(std::holds_alternative<ConfigureAudio>(*decoded));
        CHECK(std::get<ConfigureAudio>(*decoded) == message);
    }

    const Bytes unknown{0x02, 0x11, 0x00, 0x00, 0x00, 0x07, 0x01, 0x00, 0x01, 0xF4, 0x00, 0x02, 0x00};
    const auto refused = decodeToServerFrame(FrameContext::Control, unknown);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error() == DecodeError::InvalidEnum);

    const Bytes notABoolean{0x02, 0x11, 0x00, 0x00, 0x00, 0x07, 0x01, 0x00, 0x01, 0xF4, 0x00, 0x00, 0x02};
    const auto badDup = decodeToServerFrame(FrameContext::Control, notABoolean);
    REQUIRE_FALSE(badDup.has_value());
    CHECK(badDup.error() == DecodeError::InvalidBool);
}

TEST_CASE("R12: an audio session says which of the four codecs it carries")
{
    for (const auto& [codec, name] : {std::pair{AudioCodec::Opus, "opus"}, std::pair{AudioCodec::Aac, "aac"},
                                      std::pair{AudioCodec::Flac, "flac"}, std::pair{AudioCodec::Raw, "raw"}}) {
        const AudioSessionInfo info{.codec = codec, .sampleRate = 48'000, .channels = 2};
        const auto packet = encodeAudioSession(1, info);
        REQUIRE(packet.has_value());
        CHECK(packet->size() == kMediaHeaderSize + 6);
        const auto decoded = decodeMediaPacket(MediaChannel::Audio, *packet);
        REQUIRE(decoded.has_value());
        const auto* described = std::get_if<AudioSessionInfo>(&decoded->session);
        REQUIRE(described != nullptr);
        CHECK(described->codec == codec);
        CHECK(enumName(described->codec) == name);
    }

    const auto unknown = static_cast<AudioCodec>(5);
    const auto refused =
        encodeAudioSession(1, AudioSessionInfo{.codec = unknown, .sampleRate = 48'000, .channels = 2});
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error() == EncodeError::ValueOutOfRange);
}

TEST_CASE("R12: RestartVideo carries the reason in one byte and every byte value is taken")
{
    const auto keyFrameTimeout = encodeFrame(RestartVideo{.reason = RestartVideo::kReasonKeyFrameTimeout});
    REQUIRE(keyFrameTimeout.has_value());
    CHECK(*keyFrameTimeout == Bytes{0x02, 0x07, 0x00, 0x00, 0x00, 0x01, 0x01});

    const auto decoded = decodeToServerFrame(FrameContext::Control, *keyFrameTimeout);
    REQUIRE(decoded.has_value());
    REQUIRE(std::holds_alternative<RestartVideo>(*decoded));
    CHECK(std::get<RestartVideo>(*decoded).reason == 1);

    const Bytes reserved{0x02, 0x07, 0x00, 0x00, 0x00, 0x01, 0x7F};
    const auto reservedDecoded = decodeToServerFrame(FrameContext::Control, reserved);
    REQUIRE(reservedDecoded.has_value());
    CHECK(std::get<RestartVideo>(*reservedDecoded).reason == 0x7F);

    const Bytes empty{0x02, 0x07, 0x00, 0x00, 0x00, 0x00};
    const auto truncated = decodeToServerFrame(FrameContext::Control, empty);
    REQUIRE_FALSE(truncated.has_value());
    CHECK(truncated.error() == DecodeError::Truncated);

    const auto onVideo = encodeFrame(RestartVideo{.reason = 1});
    REQUIRE(onVideo.has_value());
    CHECK_FALSE(decodeToServerFrame(FrameContext::Bulk, *onVideo).has_value());
}

TEST_CASE("R12: ConfigureVideo ends with the encoder's name, which is empty when the phone picks one")
{
    ConfigureVideo automatic;
    automatic.codec = VideoCodec::H264;
    automatic.maxSize = 1080;
    const auto bare = encodeFrame(automatic);
    REQUIRE(bare.has_value());
    CHECK((*bare)[bare->size() - 9] == 0x00);
    const auto bareDecoded = decodeToServerFrame(FrameContext::Control, *bare);
    REQUIRE(bareDecoded.has_value());
    CHECK(std::get<ConfigureVideo>(*bareDecoded).encoder.empty());

    ConfigureVideo named = automatic;
    named.encoder = "c2.android.avc.encoder";
    const auto chosen = encodeFrame(named);
    REQUIRE(chosen.has_value());
    CHECK(chosen->size() == bare->size() + named.encoder.size());
    const auto chosenDecoded = decodeToServerFrame(FrameContext::Control, *chosen);
    REQUIRE(chosenDecoded.has_value());
    CHECK(std::get<ConfigureVideo>(*chosenDecoded).encoder == named.encoder);

    named.encoder.assign(ConfigureVideo::kMaxEncoderName + 1, 'e');
    CHECK_FALSE(encodeFrame(named).has_value());

    const Bytes withoutName(bare->begin(), bare->end() - 9);
    const auto refused = decodeToServerFrame(FrameContext::Control, withoutName);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error() == DecodeError::Truncated);
}

TEST_CASE("R12: ResizeDisplay carries the new size of an independent display in two 16-bit sides")
{
    const auto encoded = encodeFrame(ResizeDisplay{.width = 1080, .height = 2400});
    REQUIRE(encoded.has_value());
    CHECK(*encoded == Bytes{0x02, 0x08, 0x00, 0x00, 0x00, 0x04, 0x04, 0x38, 0x09, 0x60});

    const auto decoded = decodeToServerFrame(FrameContext::Control, *encoded);
    REQUIRE(decoded.has_value());
    REQUIRE(std::holds_alternative<ResizeDisplay>(*decoded));
    CHECK(std::get<ResizeDisplay>(*decoded) == ResizeDisplay{.width = 1080, .height = 2400});

    const auto least = encodeFrame(ResizeDisplay{.width = ResizeDisplay::kMinimumSide,
                                                 .height = ResizeDisplay::kMinimumSide});
    REQUIRE(least.has_value());
    CHECK(decodeToServerFrame(FrameContext::Control, *least).has_value());

    const auto tooNarrow = encodeFrame(ResizeDisplay{.width = ResizeDisplay::kMinimumSide - 1, .height = 1080});
    CHECK_FALSE(tooNarrow.has_value());
    CHECK(tooNarrow.error() == EncodeError::ValueOutOfRange);
    CHECK_FALSE(encodeFrame(ResizeDisplay{.width = 1080, .height = ResizeDisplay::kMaximumSide + 1}).has_value());

    const Bytes tooWide{0x02, 0x08, 0x00, 0x00, 0x00, 0x04, 0x20, 0x01, 0x04, 0x38};
    const auto refused = decodeToServerFrame(FrameContext::Control, tooWide);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error() == DecodeError::OutOfRange);

    const Bytes shortFrame{0x02, 0x08, 0x00, 0x00, 0x00, 0x02, 0x04, 0x38};
    const auto truncated = decodeToServerFrame(FrameContext::Control, shortFrame);
    REQUIRE_FALSE(truncated.has_value());
    CHECK(truncated.error() == DecodeError::Truncated);

    const Bytes trailing{0x02, 0x08, 0x00, 0x00, 0x00, 0x05, 0x04, 0x38, 0x09, 0x60, 0x00};
    const auto extra = decodeToServerFrame(FrameContext::Control, trailing);
    REQUIRE_FALSE(extra.has_value());
    CHECK(extra.error() == DecodeError::TrailingBytes);

    const auto resize = encodeFrame(ResizeDisplay{.width = 1080, .height = 2400});
    REQUIRE(resize.has_value());
    CHECK_FALSE(decodeToClientFrame(FrameContext::Control, *resize).has_value());
    CHECK_FALSE(decodeToServerFrame(FrameContext::Bulk, *resize).has_value());
}

TEST_CASE("R12: ConfigureVideo carries the crop after the encoder's name, and zero width or height means no crop")
{
    ConfigureVideo whole;
    whole.codec = VideoCodec::H264;
    const auto plain = encodeFrame(whole);
    REQUIRE(plain.has_value());
    const auto plainDecoded = decodeToServerFrame(FrameContext::Control, *plain);
    REQUIRE(plainDecoded.has_value());
    const ConfigureVideo& readWhole = std::get<ConfigureVideo>(*plainDecoded);
    CHECK(readWhole.cropX == 0);
    CHECK(readWhole.cropY == 0);
    CHECK(readWhole.cropWidth == 0);
    CHECK(readWhole.cropHeight == 0);

    ConfigureVideo cropped = whole;
    cropped.displayId = 1;
    cropped.cropX = 120;
    cropped.cropY = 240;
    cropped.cropWidth = 1080;
    cropped.cropHeight = 1440;
    const auto box = encodeFrame(cropped);
    REQUIRE(box.has_value());
    CHECK(box->size() == plain->size());
    const auto boxDecoded = decodeToServerFrame(FrameContext::Control, *box);
    REQUIRE(boxDecoded.has_value());
    CHECK(std::get<ConfigureVideo>(*boxDecoded) == cropped);

    ConfigureVideo half = cropped;
    half.cropWidth = 0;
    half.cropHeight = 1440;
    half.cropX = 65535;
    const auto halfBox = encodeFrame(half);
    REQUIRE(halfBox.has_value());
    const auto halfDecoded = decodeToServerFrame(FrameContext::Control, *halfBox);
    REQUIRE(halfDecoded.has_value());
    CHECK(std::get<ConfigureVideo>(*halfDecoded).cropWidth == 0);
    CHECK(std::get<ConfigureVideo>(*halfDecoded).cropHeight == 1440);

    const Bytes withoutCrop(plain->begin(), plain->end() - 8);
    const auto cut = decodeToServerFrame(FrameContext::Control, withoutCrop);
    REQUIRE_FALSE(cut.has_value());
    CHECK(cut.error() == DecodeError::Truncated);
}

TEST_CASE("R12: a video session says which part of the display the picture covers")
{
    VideoSessionInfo info;
    info.frameWidth = 1080;
    info.frameHeight = 1440;
    info.displayId = 1;
    info.displayWidth = 1080;
    info.displayHeight = 2400;
    info.cropY = 240;
    info.cropWidth = 1080;
    info.cropHeight = 1440;
    const auto encoded = encodeVideoSession(7, info);
    REQUIRE(encoded.has_value());
    const auto decoded = decodeMediaPacket(MediaChannel::Video, *encoded);
    REQUIRE(decoded.has_value());
    const auto* read = std::get_if<VideoSessionInfo>(&decoded->session);
    REQUIRE(read != nullptr);
    CHECK(*read == info);

    VideoSessionInfo whole;
    whole.frameWidth = 1080;
    whole.frameHeight = 2400;
    whole.displayWidth = 1080;
    whole.displayHeight = 2400;
    const auto plain = encodeVideoSession(1, whole);
    REQUIRE(plain.has_value());
    CHECK(plain->size() == encoded->size());
    const auto plainDecoded = decodeMediaPacket(MediaChannel::Video, *plain);
    REQUIRE(plainDecoded.has_value());
    const auto* readWhole = std::get_if<VideoSessionInfo>(&plainDecoded->session);
    REQUIRE(readWhole != nullptr);
    CHECK(readWhole->cropWidth == 0);
    CHECK(readWhole->cropHeight == 0);

    const Bytes shortSession(encoded->begin(), encoded->end() - 2);
    CHECK_FALSE(decodeMediaPacket(MediaChannel::Video, shortSession).has_value());
}

TEST_CASE("R12: a video session written before the crop fields reads as an uncropped picture, as recordings hold it")
{
    VideoSessionInfo info;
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
    const auto encoded = encodeVideoSession(3, info);
    REQUIRE(encoded.has_value());
    REQUIRE(encoded->size() == kMediaHeaderSize + kVideoSessionSize);
    const auto withPayload = [&encoded](std::size_t length) {
        Bytes packet(encoded->begin(), encoded->begin() + static_cast<std::ptrdiff_t>(kMediaHeaderSize));
        for (std::size_t index = 0; index < 4; ++index) {
            packet[16 + index] = static_cast<std::uint8_t>((length >> (24U - 8U * index)) & 0xFFU);
        }
        for (std::size_t at = 0; at < length; ++at) {
            packet.push_back(at < kVideoSessionSize ? (*encoded)[kMediaHeaderSize + at] : std::uint8_t{0});
        }
        return packet;
    };

    const auto old = decodeMediaPacket(MediaChannel::Video, withPayload(kUncroppedVideoSessionSize));
    REQUIRE(old.has_value());
    const auto* read = std::get_if<VideoSessionInfo>(&old->session);
    REQUIRE(read != nullptr);
    VideoSessionInfo uncropped = info;
    uncropped.cropX = 0;
    uncropped.cropY = 0;
    uncropped.cropWidth = 0;
    uncropped.cropHeight = 0;
    CHECK(*read == uncropped);

    const auto partial = decodeMediaPacket(MediaChannel::Video, withPayload(kUncroppedVideoSessionSize + 4));
    REQUIRE_FALSE(partial.has_value());
    CHECK(partial.error() == DecodeError::Truncated);
    const auto longer = decodeMediaPacket(MediaChannel::Video, withPayload(kVideoSessionSize + 1));
    REQUIRE_FALSE(longer.has_value());
    CHECK(longer.error() == DecodeError::TrailingBytes);
}
