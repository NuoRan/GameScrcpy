#include "gs/bp/Folder.h"

#include "gs/bp/Context.h"
#include "gs/bp/Starter.h"

#include <gs/input/KeyHints.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <system_error>
#include <utility>

namespace gs::bp {

namespace {

constexpr std::size_t kMostBytes = std::size_t{4} << 20;

std::string utf8Of(const std::filesystem::path& path)
{
    const std::u8string text = path.generic_u8string();
    return {text.begin(), text.end()};
}

std::filesystem::path pathOf(std::string_view utf8)
{
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(utf8.data()), utf8.size()));
}

std::string shortKeyName(const input::Chord& chord)
{
    std::string text = input::sourceName(chord.source);
    constexpr std::string_view kMouse = "Mouse.";
    constexpr std::string_view kGamepad = "Gamepad.";
    if (text.starts_with(kMouse)) {
        text.erase(0, kMouse.size());
    } else if (text.starts_with(kGamepad)) {
        text.erase(0, kGamepad.size());
    } else if (text.size() == 4 && text.starts_with("Key")) {
        text.erase(0, 3);
    } else if (text.size() == 6 && text.starts_with("Digit")) {
        text.erase(0, 5);
    } else if (text.size() == 7 && text.starts_with("Numpad")) {
        text.erase(0, 6);
    }
    if ((chord.modifiers & input::modifier::kCtrl) != 0) {
        text = "Ctrl+" + text;
    }
    if ((chord.modifiers & input::modifier::kShift) != 0) {
        text = "Shift+" + text;
    }
    if ((chord.modifiers & input::modifier::kAlt) != 0) {
        text = "Alt+" + text;
    }
    return text;
}

constexpr std::size_t kMostStemBytes = 120;

std::string trimmed(std::string made)
{
    while (!made.empty() && (made.back() == ' ' || made.back() == '.')) {
        made.pop_back();
    }
    while (!made.empty() && (made.front() == ' ' || made.front() == '.')) {
        made.erase(made.begin());
    }
    return made;
}

std::string folded(std::string_view text)
{
    std::string made(text);
    std::ranges::transform(made, made.begin(),
                           [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); });
    return made;
}

bool reservedName(std::string_view stem)
{
    const std::string head = folded(stem.substr(0, stem.find('.')));
    if (head == "con" || head == "prn" || head == "aux" || head == "nul") {
        return true;
    }
    return head.size() == 4 && (head.starts_with("com") || head.starts_with("lpt")) && head[3] >= '1' && head[3] <= '9';
}

std::string stemFor(std::string_view text)
{
    constexpr std::string_view kForbidden = "\\/:*?\"<>|";
    std::string made;
    for (const char c : text) {
        const auto value = static_cast<unsigned char>(c);
        made.push_back(value < 0x20 || kForbidden.find(c) != std::string_view::npos ? '_' : c);
    }
    made = trimmed(std::move(made));
    if (made.size() > kMostStemBytes) {
        std::size_t cut = kMostStemBytes;
        while (cut > 0 && (static_cast<unsigned char>(made[cut]) & 0xC0) == 0x80) {
            --cut;
        }
        made = trimmed(made.substr(0, cut));
    }
    if (made.empty()) {
        return "Blueprint";
    }
    return reservedName(made) ? made + "_" : made;
}

}

std::string keyFolderOf(FileRole role)
{
    switch (role) {
    case FileRole::Start:
    case FileRole::Variables:
        return std::string(kGlobalFolder);
    case FileRole::Key:
        return std::string(kKeyFolder);
    case FileRole::Library:
        return std::string(kLibraryFolder);
    case FileRole::Interface:
        return "interfaces";
    case FileRole::Legacy:
    case FileRole::Other:
        break;
    }
    return {};
}

std::string roleFileName(FileRole role)
{
    switch (role) {
    case FileRole::Start:
        return "方案启动";
    case FileRole::Variables:
        return "共享变量";
    case FileRole::Library:
        return "函数库";
    case FileRole::Key:
    case FileRole::Interface:
    case FileRole::Legacy:
    case FileRole::Other:
        break;
    }
    return {};
}

FileRole roleOfFile(std::string_view file)
{
    const std::string folder = folderOfFile(file);
    const std::string name = baseNameOf(file);
    if (folder == kGlobalFolder) {
        const std::string stem = name.substr(0, name.size() - std::string(kExtension).size());
        if (stem == roleFileName(FileRole::Start)) {
            return FileRole::Start;
        }
        if (stem == roleFileName(FileRole::Variables)) {
            return FileRole::Variables;
        }
        return FileRole::Other;
    }
    if (folder == kKeyFolder) {
        return FileRole::Key;
    }
    if (folder == kLibraryFolder) {
        return FileRole::Library;
    }
    if (folder == "interfaces") {
        return FileRole::Interface;
    }
    if (folder == "controls") {
        return FileRole::Legacy;
    }
    if (folder.empty() && name == "logic.gsbp") {
        return FileRole::Legacy;
    }
    if (folder.empty() && name == "library.gsbp") {
        return FileRole::Library;
    }
    return FileRole::Other;
}

std::string keyFileTitle(const input::Profile& profile, std::string_view control)
{
    const auto found = std::find_if(profile.controls.begin(), profile.controls.end(),
                                    [control](const input::Control& each) { return each.id == control; });
    if (found == profile.controls.end()) {
        return std::string(control);
    }
    const std::string name = found->name.empty() ? found->id : found->name;
    const std::vector<std::string> keys = keyNamesOf(profile, control);
    std::string key;
    for (const std::string& each : keys) {
        key += each;
    }
    return key.empty() ? name : key + " " + name;
}

std::vector<std::string> keyNamesOf(const input::Profile& profile, std::string_view control)
{
    std::vector<std::string> keys;
    for (const input::KeyHint& hint :
         input::keyHints(profile, input::ScreenGeometry{.width = 1.0, .height = 1.0}, std::nullopt, true)) {
        if (hint.control >= profile.controls.size() || profile.controls[hint.control].id != control) {
            continue;
        }
        for (const input::HintKey& key : hint.keys) {
            const std::string text = shortKeyName(key.input);
            if (!text.empty() && std::ranges::find(keys, text) == keys.end()) {
                keys.push_back(text);
            }
        }
        break;
    }
    return keys;
}

std::string keyFileStem(const input::Profile& profile, std::string_view control)
{
    return stemFor(keyFileTitle(profile, control));
}

std::string fileNameFor(std::string_view title, const std::vector<std::string>& taken)
{
    const std::string wanted = stemFor(title);
    const auto used = [&taken](const std::string& name) {
        const std::string key = folded(name);
        return std::ranges::any_of(taken, [&key](const std::string& each) { return folded(each) == key; });
    };
    std::string made = wanted + std::string(kExtension);
    for (int number = 2; number < 1000 && used(made); ++number) {
        made = wanted + " " + std::to_string(number) + std::string(kExtension);
    }
    return made;
}

std::string baseNameOf(std::string_view file)
{
    const std::size_t slash = file.rfind('/');
    return std::string(slash == std::string_view::npos ? file : file.substr(slash + 1));
}

std::string folderOfFile(std::string_view file)
{
    const std::size_t slash = file.rfind('/');
    return std::string(slash == std::string_view::npos ? std::string_view() : file.substr(0, slash));
}

std::string controlOfKeyFile(const std::filesystem::path& folder, std::string_view file)
{
    std::error_code failure;
    const std::filesystem::path where = folder / pathOf(file);
    if (!std::filesystem::is_regular_file(where, failure)) {
        return {};
    }
    const std::uintmax_t size = std::filesystem::file_size(where, failure);
    if (failure || size > kMostBytes) {
        return {};
    }
    std::ifstream in(where, std::ios::binary);
    if (!in) {
        return {};
    }
    const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    const ReadResult read = readAsset(text);
    if (!read.asset || read.asset->kind != AssetKind::Control) {
        return {};
    }
    return read.asset->control;
}

FolderState readFolder(const std::filesystem::path& folder, const input::Profile* profile)
{
    FolderState state;
    std::error_code failure;
    if (!std::filesystem::is_directory(folder, failure)) {
        state.problem = "the profile folder cannot be read: " + utf8Of(folder);
        return state;
    }
    std::vector<std::filesystem::path> paths;
    std::filesystem::recursive_directory_iterator entry(folder, failure);
    const std::filesystem::recursive_directory_iterator last;
    while (!failure && entry != last) {
        std::error_code kind;
        if (entry->is_regular_file(kind) && utf8Of(entry->path().extension()) == kExtension) {
            paths.push_back(entry->path());
        }
        entry.increment(failure);
    }
    std::sort(paths.begin(), paths.end(), [](const std::filesystem::path& left, const std::filesystem::path& right) {
        return left.generic_u8string() < right.generic_u8string();
    });
    std::set<std::string, std::less<>> known;
    if (profile != nullptr) {
        for (const input::Control& control : profile->controls) {
            known.insert(control.id);
        }
    }
    const auto titled = [](std::string_view file) {
        const std::string name = baseNameOf(file);
        return name.substr(0, name.size() - std::string(kExtension).size());
    };
    for (const std::filesystem::path& path : paths) {
        std::error_code relative;
        const std::string file = utf8Of(std::filesystem::relative(path, folder, relative));
        if (relative || file.empty()) {
            continue;
        }
        FolderFile made;
        made.file = file;
        made.role = roleOfFile(file);
        if (made.role == FileRole::Legacy) {
            state.legacy = true;
        }
        if (made.role == FileRole::Key) {
            made.control = controlOfKeyFile(folder, file);
            made.unreadable = made.control.empty();
            if (!made.control.empty() && profile != nullptr) {
                const auto found = std::find_if(profile->controls.begin(), profile->controls.end(),
                                                [&made](const input::Control& each) {
                                                    return each.id == made.control;
                                                });
                if (found != profile->controls.end()) {
                    const std::size_t shape = found->kind.index();
                    if (shape < input::kControlTypeNames.size()) {
                        std::string type(input::kControlTypeNames[shape]);
                        if (!type.empty()) {
                            type[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(type[0])));
                        }
                        made.shape = std::move(type);
                    }
                }
                made.title = keyFileTitle(*profile, made.control);
                made.keys = keyNamesOf(*profile, made.control);
                made.nameOutdated = titled(file) != keyFileStem(*profile, made.control);
                made.missing = !known.contains(made.control);
            }
        } else if (made.role == FileRole::Start) {
            made.title = roleFileName(FileRole::Start);
        } else if (made.role == FileRole::Variables) {
            made.title = roleFileName(FileRole::Variables);
        } else {
            made.title = titled(file);
        }
        state.files.push_back(std::move(made));
    }
    return state;
}

FolderPlan planKeyFile(const std::filesystem::path& folder, const input::Profile& profile,
                       const Context& environment, std::string_view control)
{
    FolderPlan plan;
    if (control.empty()) {
        plan.problem = "the file names no component";
        return plan;
    }
    std::vector<std::string> taken;
    const FolderState state = readFolder(folder, &profile);
    for (const FolderFile& file : state.files) {
        if (file.role == FileRole::Key) {
            taken.push_back(baseNameOf(file.file));
        }
    }
    const std::string stem = keyFileStem(profile, control);
    plan.file = std::string(kKeyFolder) + "/" + fileNameFor(stem, taken);
    plan.contents = writeAsset(controlStarter(environment, control));
    plan.write = true;
    return plan;
}

FolderPlan planKeyRename(const std::filesystem::path& folder, const input::Profile& profile, std::string_view file,
                         std::string_view control)
{
    FolderPlan plan;
    if (control.empty() || roleOfFile(file) != FileRole::Key) {
        plan.problem = "only a key file follows its component";
        return plan;
    }
    std::vector<std::string> taken;
    const FolderState state = readFolder(folder, &profile);
    for (const FolderFile& each : state.files) {
        if (each.role == FileRole::Key && each.file != file) {
            taken.push_back(baseNameOf(each.file));
        }
    }
    const std::string wanted = std::string(kKeyFolder) + "/"
                             + fileNameFor(keyFileStem(profile, control), taken);
    if (wanted == file) {
        return plan;
    }
    plan.file = wanted;
    plan.remove = std::string(file);
    plan.write = true;
    return plan;
}

bool keyFileIsDefault(const std::filesystem::path& folder, std::string_view file, const Context& environment)
{
    if (roleOfFile(file) != FileRole::Key) {
        return false;
    }
    std::string text;
    {
        std::error_code failure;
        const std::filesystem::path where = folder / pathOf(file);
        if (!std::filesystem::is_regular_file(where, failure)) {
            return false;
        }
        const std::uintmax_t size = std::filesystem::file_size(where, failure);
        if (failure || size > kMostBytes) {
            return false;
        }
        std::ifstream in(where, std::ios::binary);
        if (!in) {
            return false;
        }
        text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    const ReadResult read = readAsset(text);
    if (!read.asset || read.asset->kind != AssetKind::Control) {
        return false;
    }
    return isControlStarter(*read.asset, environment);
}

}
