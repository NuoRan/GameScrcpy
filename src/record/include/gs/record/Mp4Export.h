#pragma once

#include <gs/base/Expected.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace gs::record {

enum class Container : std::uint8_t { Mp4, Mkv };

struct ExportOptions {
    Container container = Container::Mp4;
    bool audioOnly = false;
};

struct ExportedVideo {
    std::filesystem::path file;
    std::int64_t durationUs = 0;
    int width = 0;
    int height = 0;
    bool audio = false;
    bool truncated = false;
};

[[nodiscard]] std::string_view containerExtension(Container container, bool audioOnly) noexcept;
[[nodiscard]] std::string_view containerName(Container container) noexcept;

[[nodiscard]] std::vector<std::uint8_t> opusSilencePacket(int channels);

[[nodiscard]] Expected<std::vector<ExportedVideo>, std::string> exportMedia(const std::filesystem::path& recording,
                                                                            ExportOptions options);
[[nodiscard]] Expected<std::vector<ExportedVideo>, std::string> exportMp4(const std::filesystem::path& recording);

}
