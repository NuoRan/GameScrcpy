#include "ScriptProject.h"

#include <gs/input/Profile.h>
#include <gs/platform/AtomicFile.h>
#include <gs/script/ApiFiles.h>

#include <nlohmann/json.hpp>

#include <windows.h>

#include <fstream>
#include <iterator>
#include <system_error>

namespace gs::cli {

namespace fs = std::filesystem;

namespace {

std::wstring environmentText(const wchar_t* name)
{
    std::wstring value(32767, L'\0');
    const DWORD length = GetEnvironmentVariableW(name, value.data(), static_cast<DWORD>(value.size()));
    if (length == 0 || length >= value.size()) {
        return {};
    }
    value.resize(length);
    return value;
}

}

std::string utf8(const fs::path& path)
{
    const std::u8string text = path.generic_u8string();
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

fs::path pathOf(std::string_view text)
{
    return fs::path(std::u8string(reinterpret_cast<const char8_t*>(text.data()), text.size()));
}

std::optional<std::string> readText(const fs::path& file)
{
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    return std::string{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

bool writeText(const fs::path& file, std::string_view contents)
{
    std::error_code error;
    fs::create_directories(file.parent_path(), error);
    return !error && !platform::writeFileAtomically(file, contents);
}

bool isProfileFolder(const fs::path& folder)
{
    std::error_code error;
    return fs::is_regular_file(folder / pathOf(kProfileFile), error);
}

namespace {

constexpr std::string_view kTaskFile = "task.json";
constexpr std::string_view kTaskBlueprint = "task.gsbp";
constexpr std::string_view kTaskCode = "task.ts";

bool taskFolder(const fs::path& folder)
{
    std::error_code error;
    return fs::is_regular_file(folder / pathOf(kTaskFile), error);
}

bool taskEntryName(std::string_view name)
{
    return name == kTaskCode || name == kTaskBlueprint;
}

std::optional<std::string> namedTaskEntry(const fs::path& folder)
{
    const std::optional<std::string> text = readText(folder / pathOf(kTaskFile));
    if (!text) {
        return std::nullopt;
    }
    const nlohmann::json root = nlohmann::json::parse(*text, nullptr, false);
    if (root.is_discarded() || !root.is_object()) {
        return std::nullopt;
    }
    const auto chosen = root.find("entry");
    if (chosen == root.end() || !chosen->is_string()) {
        return std::nullopt;
    }
    const std::string name = chosen->get<std::string>();
    std::error_code error;
    if (!taskEntryName(name) || !fs::is_regular_file(folder / pathOf(name), error)) {
        return std::nullopt;
    }
    return name;
}

std::vector<std::string> taskEntriesIn(const fs::path& folder)
{
    std::vector<std::string> found;
    for (const std::string_view name : {kTaskBlueprint, kTaskCode}) {
        std::error_code error;
        if (fs::is_regular_file(folder / pathOf(name), error)) {
            found.emplace_back(name);
        }
    }
    return found;
}

}

bool taskEntryClash(const fs::path& folder)
{
    return taskFolder(folder) && taskEntriesIn(folder).size() > 1 && !namedTaskEntry(folder).has_value();
}

std::optional<std::string> entryOf(const fs::path& folder)
{
    const bool profile = isProfileFolder(folder);
    if (!profile) {
        if (const std::optional<std::string> chosen = namedTaskEntry(folder)) {
            return chosen;
        }
    }
    const std::string_view candidates[] = {profile ? "logic.ts" : "src/main.ts", profile ? "logic.js" : "src/main.js",
                                           "task.ts", "component.ts", profile ? "logic.gsbp" : "task.gsbp",
                                           "component.gsbp"};
    for (const std::string_view candidate : candidates) {
        std::error_code error;
        if (fs::is_regular_file(folder / pathOf(candidate), error)) {
            return std::string(candidate);
        }
    }
    return std::nullopt;
}

Expected<ProjectProfile, std::vector<std::string>> loadProjectProfile(const fs::path& file)
{
    const std::optional<std::string> text = readText(file);
    if (!text) {
        return makeUnexpected(std::vector<std::string>{"$: the profile cannot be read"});
    }
    const input::LoadResult loaded = input::loadProfile(*text);
    std::vector<std::string> problems;
    for (const input::Diagnostic& diagnostic : loaded.diagnostics) {
        if (diagnostic.severity == input::Severity::Error) {
            problems.push_back(diagnostic.detail.empty() ? diagnostic.path : diagnostic.path + ": " + diagnostic.detail);
        }
    }
    if (!problems.empty()) {
        return makeUnexpected(std::move(problems));
    }
    ProjectProfile profile;
    for (const input::Control& control : loaded.profile.controls) {
        profile.controls.push_back({control.id, control.name,
                                    std::string(input::kControlTypeNames[control.kind.index()]), control.enabled,
                                    input::controlSettings(control)});
    }
    for (const input::Variable& variable : loaded.profile.vars) {
        profile.states.push_back({variable.id, variable.name,
                                  std::visit([](const auto& each) { return script::VarValue(each); }, variable.initial)});
    }
    return profile;
}

std::string apiDeclarations()
{
    for (const script::ApiFile& file : script::apiFiles()) {
        if (file.path == kApiTypesFile) {
            return file.contents;
        }
    }
    return {};
}

fs::path programFolder()
{
    std::wstring buffer(MAX_PATH, L'\0');
    for (;;) {
        const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0) {
            return {};
        }
        if (length < buffer.size()) {
            buffer.resize(length);
            return fs::path(buffer).parent_path();
        }
        buffer.resize(buffer.size() * 2);
    }
}

fs::path dataFolder()
{
    if (const std::wstring overridden = environmentText(L"GS_DATA_DIR"); !overridden.empty()) {
        return fs::path(overridden);
    }
    std::error_code error;
    if (fs::exists(programFolder() / "portable.flag", error)) {
        return programFolder() / "data";
    }
    const std::wstring roaming = environmentText(L"APPDATA");
    return roaming.empty() ? fs::path() : fs::path(roaming) / "GameScrcpy";
}

void writeTo(Stream stream, std::string_view text)
{
    const HANDLE handle = GetStdHandle(stream == Stream::Out ? STD_OUTPUT_HANDLE : STD_ERROR_HANDLE);
    if (text.empty() || handle == nullptr || handle == INVALID_HANDLE_VALUE) {
        return;
    }
    DWORD written = 0;
    DWORD mode = 0;
    if (GetConsoleMode(handle, &mode)) {
        const int size = static_cast<int>(text.size());
        const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), size, nullptr, 0);
        std::wstring wide(static_cast<std::size_t>(length), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, text.data(), size, wide.data(), length);
        WriteConsoleW(handle, wide.data(), static_cast<DWORD>(wide.size()), &written, nullptr);
        return;
    }
    WriteFile(handle, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
}

}
