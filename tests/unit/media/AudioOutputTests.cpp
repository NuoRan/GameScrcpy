#include "AudioOutput.h"

#include <doctest/doctest.h>

#include <chrono>
#include <string>

using gs::media::audioProblemText;
using gs::media::audioRetryDelay;
using namespace std::chrono_literals;

TEST_CASE("R10: an audio output that cannot open is tried again after 1, 2, 4, 8 and 16 seconds, then every 30")
{
    CHECK(audioRetryDelay(0) == 1000ms);
    CHECK(audioRetryDelay(1) == 2000ms);
    CHECK(audioRetryDelay(2) == 4000ms);
    CHECK(audioRetryDelay(3) == 8000ms);
    CHECK(audioRetryDelay(4) == 16000ms);
    CHECK(audioRetryDelay(5) == 30000ms);
    CHECK(audioRetryDelay(6) == 30000ms);
    CHECK(audioRetryDelay(99) == 30000ms);
    CHECK(audioRetryDelay(-3) == 1000ms);
}

TEST_CASE("R10: the audio problem says which device could not be opened and with what error")
{
    const std::string text = audioProblemText(0x88890008U);
    CHECK(text == std::string("the default output device cannot be opened (0x88890008)"));
    CHECK_FALSE(audioProblemText(0).empty());
}
