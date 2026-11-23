#pragma once

#include "gs/vision/Image.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace gs::vision {

inline constexpr int kGlanceSide = 64;
inline constexpr int kGlanceStep = 24;

struct Glance {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> luma;

    [[nodiscard]] bool empty() const noexcept { return luma.empty(); }

    friend bool operator==(const Glance&, const Glance&) = default;
};

[[nodiscard]] Glance glanceOf(ImageView source);
[[nodiscard]] double changedShare(const Glance& before, const Glance& after) noexcept;

class GlanceTable
{
public:
    explicit GlanceTable(std::size_t most);

    [[nodiscard]] bool look(const std::string& key, Glance seen, double threshold);

private:
    struct Entry {
        Glance glance;
        std::uint64_t used = 0;
    };

    std::size_t m_most;
    std::uint64_t m_clock = 0;
    std::map<std::string, Entry> m_entries;
};

}
