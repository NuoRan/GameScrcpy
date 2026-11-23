#include "Channel.h"

#include <doctest/doctest.h>

#include <optional>
#include <string>

using gs::exthost::detail::Channel;
using gs::exthost::detail::Kind;
using gs::exthost::detail::Message;
using gs::exthost::detail::ReadResult;
using gs::exthost::detail::Ring;

TEST_CASE("R11: a ring says whether the next message fits before it is written")
{
    std::optional<Channel> channel = Channel::create();
    REQUIRE(channel.has_value());
    Ring& ring = channel->toApp();
    const std::string small(1024, 'a');
    CHECK(ring.hasRoomFor(small));
    CHECK(ring.write(Kind::Log, 1, small));
    CHECK(ring.hasRoomFor(small));

    Message message;
    REQUIRE(ring.read(message) == ReadResult::Read);
    CHECK(message.payload == small);
    CHECK(ring.hasRoomFor(small));
}

TEST_CASE("R11: a full ring refuses a message that does not fit and says so before the write")
{
    std::optional<Channel> channel = Channel::create();
    REQUIRE(channel.has_value());
    Ring& ring = channel->toApp();
    const std::string big(256 * 1024, 'b');
    int written = 0;
    for (int at = 0; at < 16; ++at) {
        if (!ring.hasRoomFor(big)) {
            break;
        }
        REQUIRE(ring.write(Kind::Log, static_cast<std::uint64_t>(at), big));
        ++written;
    }
    REQUIRE(written > 0);
    CHECK_FALSE(ring.hasRoomFor(big));

    Message message;
    for (int at = 0; at < written; ++at) {
        REQUIRE(ring.read(message) == ReadResult::Read);
    }
    CHECK(ring.read(message) == ReadResult::Empty);
    CHECK(ring.hasRoomFor(big));
}

TEST_CASE("R11: a message longer than the ring takes is never claimed to fit")
{
    std::optional<Channel> channel = Channel::create();
    REQUIRE(channel.has_value());
    Ring& ring = channel->toApp();
    const std::string tooLong(gs::exthost::detail::kMostPayloadBytes + 1, 'c');
    CHECK_FALSE(ring.hasRoomFor(tooLong));
    CHECK_FALSE(ring.write(Kind::Log, 0, tooLong));
}