#pragma once

#include <cstdint>

namespace gs::app {

inline constexpr std::int32_t kSponsorEvery = 10;
inline constexpr char kSponsorUrl[] = "https://afdian.com/a/GameScrcpy?utm_source=copylink&utm_medium=link";

[[nodiscard]] constexpr std::int32_t sponsorMilestoneDue(std::int32_t launches, std::int32_t asked) noexcept
{
    const std::int32_t due = launches / kSponsorEvery * kSponsorEvery;
    return due > asked ? due : 0;
}

}
