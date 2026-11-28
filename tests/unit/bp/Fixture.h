#pragma once

#include <gs/bp/Api.h>
#include <gs/bp/Asset.h>
#include <gs/bp/Context.h>

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace bp_test {

class Scratch
{
public:
    Scratch()
        : m_root(std::filesystem::temp_directory_path() /
                 ("gs_bp_" + std::to_string(std::random_device{}()) + std::to_string(std::random_device{}())))
    {
        std::filesystem::create_directories(m_root);
    }

    ~Scratch()
    {
        std::error_code error;
        std::filesystem::remove_all(m_root, error);
    }

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    [[nodiscard]] const std::filesystem::path& path() const noexcept { return m_root; }

private:
    std::filesystem::path m_root;
};

inline std::string readFile(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

inline std::filesystem::path utf8Path(std::string_view text)
{
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(text.data()), text.size()));
}

inline std::shared_ptr<const gs::bp::Api> api()
{
    static const std::shared_ptr<const gs::bp::Api> loaded =
        gs::bp::loadApi(readFile(std::filesystem::path(GS_SDK_DIR) / "api-report.json"),
                        readFile(std::filesystem::path(GS_SDK_DIR) / "types" / "gamescrcpy.d.ts"))
            .api;
    return loaded;
}

class KeyLabels final : public gs::bp::Labels
{
public:
    std::map<std::string, std::string, std::less<>> texts;
    bool missingIsEmpty = false;

    [[nodiscard]] std::string text(std::string_view key) const override
    {
        const auto found = texts.find(key);
        if (found != texts.end()) {
            return found->second;
        }
        return missingIsEmpty ? std::string() : std::string(key);
    }

    [[nodiscard]] std::string english(std::string_view key) const override { return std::string(key); }

    [[nodiscard]] std::string keyName(std::string_view key) const override { return std::string(key); }
};

inline const KeyLabels& labels()
{
    static const KeyLabels instance = [] {
        KeyLabels made;
        made.texts["reason:badValue"] = "That is not a value this pin takes";
        made.texts["reason:badValueAt"] = "“%1” does not take this value";
        made.texts["reason:pinType"] = "“%1” is not a type for the pin “%2”";
        made.texts["reason:range"] = "That number must be from %1 to %2";
        made.texts["reason:defaultFirst"] = "The default action always comes first in its event";
        made.texts["badge:code"] = "Code";
        made.texts["node:get"] = "Get %1";
        return made;
    }();
    return instance;
}

inline std::shared_ptr<gs::bp::Context> context(std::string fileName = "logic.gsbp")
{
    auto made = std::make_shared<gs::bp::Context>();
    made->api = api();
    made->labels = &labels();
    made->fileName = fileName;
    made->ownControl = gs::bp::ownControlOf(fileName);
    made->controls = {
        {.id = "holdF", .name = "Fire", .type = "Hold", .key = "F"},
        {.id = "tapG", .name = "Pick", .type = "Tap", .key = "G"},
        {.id = "turboMouseLeft", .name = "Burst", .type = "Turbo", .key = "MouseLeft"},
        {.id = "moveWASD", .name = "Move", .type = "Wasd", .key = "W"},
        {.id = "camera", .name = "Look", .type = "Camera", .key = "MouseMove"},
    };
    made->vars = {{.id = "inCar", .name = "In car", .kind = "toggle"}};
    made->images = {{.name = "pickup", .preview = ""}};
    made->regions = {"bag"};
    made->points = {"door"};
    return made;
}

inline gs::bp::Asset parse(std::string_view json)
{
    gs::bp::ReadResult read = gs::bp::readAsset(json);
    return read.asset ? *read.asset : gs::bp::Asset{};
}

}
