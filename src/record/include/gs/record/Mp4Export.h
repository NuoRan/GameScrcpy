#pragma once

#include <gs/base/Expected.h>
#include <gs/protocol/Messages.h>

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <utility>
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

struct ExportError {
    std::string code;
    std::string english;

    [[nodiscard]] static ExportError plain(std::string text)
    {
        ExportError error;
        error.english = std::move(text);
        return error;
    }

    operator std::string() const { return english; }
};

[[nodiscard]] std::string_view containerExtension(Container container, bool audioOnly) noexcept;
[[nodiscard]] std::string_view containerName(Container container) noexcept;

[[nodiscard]] std::vector<std::uint8_t> opusSilencePacket(int channels);

[[nodiscard]] bool mp4HoldsSound(const protocol::AudioSessionInfo& info, std::span<const std::uint8_t> configuration);

[[nodiscard]] Expected<std::vector<ExportedVideo>, ExportError> exportMedia(const std::filesystem::path& recording,
                                                                            ExportOptions options);
[[nodiscard]] Expected<std::vector<ExportedVideo>, ExportError> exportMp4(const std::filesystem::path& recording);

}