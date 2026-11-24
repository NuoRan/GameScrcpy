#include "KeyFrameGate.h"

#include <doctest/doctest.h>

#include <chrono>
#include <cstdint>

using namespace gs;
using gs::session::detail::KeyFrameGate;

namespace {

constexpr std::int64_t kFrameUs = 16'666;

protocol::MediaHeader frame(bool key, std::int64_t ptsUs = 0)
{
    protocol::MediaHeader header;
    header.kind = protocol::MediaKind::Frame;
    header.keyFrame = key;
    header.session = 1;
    header.ptsUs = ptsUs;
    return header;
}

protocol::MediaHeader description()
{
    protocol::MediaHeader header;
    header.kind = protocol::MediaKind::Session;
    header.session = 2;
    return header;
}

protocol::MediaHeader configuration()
{
    protocol::MediaHeader header;
    header.kind = protocol::MediaKind::Config;
    header.session = 2;
    return header;
}

}

TEST_CASE("after a lost packet the frames wait for a key frame, which is asked for (SPEC 10.5, WIF-003)")
{
    KeyFrameGate gate;
    auto decision = gate.admit(frame(false), 0, 0);
    CHECK((decision.deliver && !decision.askKeyFrame));

    decision = gate.admit(frame(false), 2, 1'000);
    CHECK_FALSE(decision.deliver);
    CHECK(decision.askKeyFrame);
    CHECK(gate.waiting());
    CHECK_FALSE(gate.admit(frame(false), 0, 2'000).deliver);
    CHECK(gate.admit(description(), 0, 3'000).deliver);

    decision = gate.admit(frame(true), 0, 4'000);
    CHECK(decision.deliver);
    CHECK_FALSE(decision.askKeyFrame);
    CHECK_FALSE(gate.waiting());
    CHECK(gate.admit(frame(false), 0, 5'000).deliver);
}

TEST_CASE("R10: a key frame that does not come is asked for again every 500 ms")
{
    KeyFrameGate gate;
    CHECK(gate.admit(frame(false, 0), 0, 1'000'000).deliver);
    auto decision = gate.admit(frame(false, kFrameUs), 1, 1'016'666);
    CHECK(decision.askKeyFrame);
    CHECK_FALSE(decision.deliver);

    std::int64_t askedUs = 1'016'666;
    std::int64_t ptsUs = kFrameUs;
    for (int retry = 0; retry < 4; ++retry) {
        CAPTURE(retry);
        ptsUs += kFrameUs;
        CHECK_FALSE(gate.admit(frame(false, ptsUs), 0, askedUs + 499'999).askKeyFrame);
        ptsUs += kFrameUs;
        decision = gate.admit(frame(false, ptsUs), 0, askedUs + 500'000);
        CHECK(decision.askKeyFrame);
        CHECK_FALSE(decision.deliver);
        askedUs += 500'000;
    }
    CHECK(gate.waiting());
}

TEST_CASE("R10: the packet path and the timer path together ask at most every 500 ms, and a key frame stops them")
{
    KeyFrameGate gate;
    CHECK_FALSE(gate.requestDue(1'000'000));

    auto decision = gate.admit(frame(false, 0), 1, 1'000'000);
    CHECK(decision.askKeyFrame);
    CHECK_FALSE(decision.deliver);
    CHECK_FALSE(gate.requestDue(1'100'000));

    CHECK_FALSE(gate.admit(frame(false, kFrameUs), 0, 1'499'999).askKeyFrame);
    REQUIRE(gate.requestDue(1'500'000));
    gate.noteRequest(1'500'000);
    CHECK_FALSE(gate.admit(frame(false, 2 * kFrameUs), 0, 1'600'000).askKeyFrame);
    CHECK_FALSE(gate.requestDue(1'900'000));

    CHECK(gate.admit(frame(false, 3 * kFrameUs), 0, 2'000'000).askKeyFrame);
    CHECK_FALSE(gate.requestDue(2'400'000));
    CHECK(gate.admit(frame(false, 4 * kFrameUs), 0, 2'500'000).askKeyFrame);

    decision = gate.admit(frame(true, 5 * kFrameUs), 0, 2'600'000);
    REQUIRE(decision.keyFrameWait.has_value());
    CHECK_FALSE(*decision.keyFrameWait);
    CHECK_FALSE(decision.askKeyFrame);
    CHECK_FALSE(gate.waiting());
    CHECK_FALSE(gate.requestDue(3'000'000));
}

TEST_CASE("R10: a key frame ends the wait, and the next loss asks at once and starts a new rhythm")
{
    KeyFrameGate gate;
    CHECK(gate.admit(frame(false, 0), 0, 1'000'000).deliver);
    CHECK(gate.admit(frame(false, kFrameUs), 1, 1'016'666).askKeyFrame);
    CHECK(gate.admit(frame(false, 2 * kFrameUs), 0, 1'516'666).askKeyFrame);
    const auto key = gate.admit(frame(true, 3 * kFrameUs), 0, 1'550'000);
    CHECK(key.deliver);
    CHECK_FALSE(key.askKeyFrame);
    CHECK_FALSE(gate.waiting());
    CHECK(gate.admit(frame(false, 4 * kFrameUs), 0, 1'566'666).deliver);

    const auto lost = gate.admit(frame(false, 5 * kFrameUs), 2, 1'583'332);
    CHECK(lost.askKeyFrame);
    CHECK_FALSE(lost.deliver);
    CHECK_FALSE(gate.admit(frame(false, 6 * kFrameUs), 0, 1'583'332 + 499'999).askKeyFrame);
    CHECK(gate.admit(frame(false, 7 * kFrameUs), 0, 1'583'332 + 500'000).askKeyFrame);
}

TEST_CASE("R10: while waiting, frames are held back, other packets pass, and any packet can ask again")
{
    KeyFrameGate gate;
    CHECK(gate.admit(frame(false, 0), 0, 1'000'000).deliver);
    CHECK(gate.admit(frame(false, kFrameUs), 3, 1'016'666).askKeyFrame);
    auto decision = gate.admit(frame(false, 2 * kFrameUs), 2, 1'033'332);
    CHECK_FALSE(decision.deliver);
    CHECK_FALSE(decision.askKeyFrame);
    decision = gate.admit(description(), 0, 1'040'000);
    CHECK(decision.deliver);
    CHECK_FALSE(decision.askKeyFrame);
    decision = gate.admit(configuration(), 0, 1'516'666);
    CHECK(decision.deliver);
    CHECK(decision.askKeyFrame);
    CHECK(gate.waiting());
    CHECK_FALSE(gate.admit(frame(false, 3 * kFrameUs), 0, 1'520'000).deliver);
    CHECK(gate.admit(frame(true, 4 * kFrameUs), 0, 1'530'000).deliver);
    CHECK_FALSE(gate.waiting());
}

TEST_CASE("R10: a key frame right after a loss needs no wait and no request")
{
    KeyFrameGate gate;
    CHECK(gate.admit(frame(false, 0), 0, 1'000'000).deliver);
    const auto decision = gate.admit(frame(true, kFrameUs), 4, 1'016'666);
    CHECK(decision.deliver);
    CHECK_FALSE(decision.askKeyFrame);
    CHECK_FALSE(decision.stall);
    CHECK_FALSE(gate.waiting());
    CHECK(gate.admit(frame(false, 2 * kFrameUs), 0, 1'033'332).deliver);
}

TEST_CASE("R10: the key frame that ends a wait reports how long it lasted, the packets lost and the requests")
{
    KeyFrameGate gate;
    CHECK_FALSE(gate.admit(frame(false, 0), 0, 1'000'000).stall);
    auto decision = gate.admit(frame(false, kFrameUs), 2, 1'016'666);
    CHECK(decision.askKeyFrame);
    CHECK_FALSE(decision.stall);
    CHECK(gate.admit(frame(false, 2 * kFrameUs), 0, 1'516'666).askKeyFrame);
    decision = gate.admit(frame(false, 3 * kFrameUs), 4, 1'520'000);
    CHECK_FALSE(decision.askKeyFrame);
    CHECK_FALSE(decision.stall);
    CHECK_FALSE(gate.admit(configuration(), 0, 1'530'000).stall);

    decision = gate.admit(frame(true, 4 * kFrameUs), 1, 1'666'666);
    CHECK(decision.deliver);
    CHECK_FALSE(decision.askKeyFrame);
    REQUIRE(decision.stall);
    CHECK(decision.stall->waited == std::chrono::microseconds(650'000));
    CHECK(decision.stall->lostPackets == 7);
    CHECK(decision.stall->keyFrameRequests == 2);
    CHECK_FALSE(gate.admit(frame(false, 5 * kFrameUs), 0, 1'683'332).stall);
    CHECK_FALSE(gate.admit(frame(true, 6 * kFrameUs), 0, 1'700'000).stall);

    CHECK(gate.admit(frame(false, 7 * kFrameUs), 5, 1'716'666).askKeyFrame);
    decision = gate.admit(frame(true, 8 * kFrameUs), 0, 1'733'332);
    REQUIRE(decision.stall);
    CHECK(decision.stall->waited == std::chrono::microseconds(16'666));
    CHECK(decision.stall->lostPackets == 5);
    CHECK(decision.stall->keyFrameRequests == 1);

    KeyFrameGate flooded;
    CHECK(flooded.admit(frame(false, 0), 0xFFFF'FFFFU, 1'000).askKeyFrame);
    CHECK_FALSE(flooded.admit(frame(false, kFrameUs), 0xFFFF'FFFFU, 2'000).deliver);
    decision = flooded.admit(frame(true, 2 * kFrameUs), 1, 3'000);
    REQUIRE(decision.stall);
    CHECK(decision.stall->lostPackets == 0xFFFF'FFFFU);
}

TEST_CASE("R10: the gate reports when the wait for a key frame starts and when a key frame ends it")
{
    KeyFrameGate gate;
    CHECK_FALSE(gate.admit(frame(false, 0), 0, 1'000'000).keyFrameWait);

    auto decision = gate.admit(frame(false, kFrameUs), 1, 1'016'666);
    REQUIRE(decision.keyFrameWait.has_value());
    CHECK(*decision.keyFrameWait);
    CHECK(decision.askKeyFrame);
    CHECK_FALSE(gate.admit(frame(false, 2 * kFrameUs), 0, 1'033'332).keyFrameWait);
    CHECK_FALSE(gate.admit(description(), 0, 1'040'000).keyFrameWait);
    CHECK_FALSE(gate.admit(frame(false, 3 * kFrameUs), 0, 1'516'666).keyFrameWait);

    decision = gate.admit(frame(true, 4 * kFrameUs), 0, 1'530'000);
    REQUIRE(decision.keyFrameWait.has_value());
    CHECK_FALSE(*decision.keyFrameWait);
    CHECK_FALSE(decision.askKeyFrame);

    CHECK_FALSE(gate.admit(frame(true, 5 * kFrameUs), 0, 1'550'000).keyFrameWait);
    CHECK_FALSE(gate.admit(frame(false, 6 * kFrameUs), 0, 1'566'666).keyFrameWait);

    decision = gate.admit(frame(false, 7 * kFrameUs), 2, 1'583'332);
    REQUIRE(decision.keyFrameWait.has_value());
    CHECK(*decision.keyFrameWait);
    CHECK_FALSE(decision.deliver);
}

TEST_CASE("R10: need puts the gate in the wait at once, asks at once, and reports when the next request is due")
{
    KeyFrameGate gate;
    CHECK_FALSE(gate.nextRequestUs());
    CHECK_FALSE(gate.requestDue(1'000'000));

    CHECK(gate.need(1'000'000));
    CHECK(gate.waiting());
    CHECK_FALSE(gate.need(1'100'000));
    REQUIRE(gate.nextRequestUs());
    CHECK(*gate.nextRequestUs() == 1'500'000);
    CHECK_FALSE(gate.requestDue(1'499'999));
    CHECK(gate.requestDue(1'500'000));

    gate.noteRequest(1'500'000);
    CHECK(*gate.nextRequestUs() == 2'000'000);

    const auto decision = gate.admit(frame(true, 0), 0, 2'100'000);
    CHECK(decision.deliver);
    REQUIRE(decision.stall);
    CHECK(decision.stall->keyFrameRequests == 2);
    CHECK_FALSE(gate.nextRequestUs());
    CHECK(gate.need(2'200'000));
    CHECK(*gate.nextRequestUs() == 2'700'000);
}

TEST_CASE("R11: a wait for a key frame can be read while it lasts, so the session can decide how long it is")
{
    KeyFrameGate gate;
    CHECK_FALSE(gate.waitingFor(1'000'000));

    CHECK(gate.admit(frame(false, 0), 0, 1'000'000).deliver);
    CHECK(gate.admit(frame(false, kFrameUs), 3, 1'016'666).askKeyFrame);

    auto wait = gate.waitingFor(1'500'000);
    REQUIRE(wait);
    CHECK(wait->waited == std::chrono::microseconds(1'500'000 - 1'016'666));
    CHECK(wait->lostPackets == 3);
    CHECK(wait->keyFrameRequests >= 1);

    CHECK(gate.admit(frame(true, 3 * kFrameUs), 0, 1'600'000).deliver);
    CHECK_FALSE(gate.waitingFor(1'700'000));
}
