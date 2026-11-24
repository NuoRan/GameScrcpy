#include "gs/bp/Migrate.h"

#include "gs/bp/Asset.h"
#include "gs/bp/Context.h"
#include "gs/bp/Folder.h"

#include <gs/input/Profile.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace gs::bp {

namespace {

constexpr std::string_view kStateFile = "logic.migrated.json";
constexpr std::string_view kStateFormat = "gamescrcpy.blueprintMigration";
constexpr int kStateVersion = 1;
constexpr std::size_t kMostBytes = std::size_t{4} << 20;
constexpr std::string_view kLooseFolder = "未归类";

std::string utf8Of(const std::filesystem::path& path)
{
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

std::filesystem::path pathOf(std::string_view utf8)
{
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(utf8.data()), utf8.size()));
}

bool readText(const std::filesystem::path& path, std::string& out)
{
    std::error_code failure;
    const std::uintmax_t size = std::filesystem::file_size(path, failure);
    if (failure || size > kMostBytes) {
        return false;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return false;
    }
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}

const input::Control* controlOf(const input::Profile& profile, std::string_view id)
{
    for (const input::Control& control : profile.controls) {
        if (control.id == id) {
            return &control;
        }
    }
    return nullptr;
}

std::string textIn(const Node& node, std::string_view key)
{
    if (!node.data.is_object()) {
        return {};
    }
    const auto found = node.data.find(std::string(key));
    return found != node.data.end() && found->is_string() ? found->get<std::string>() : std::string();
}

bool isStartPage(const Graph& graph)
{
    return std::ranges::any_of(graph.nodes, [](const Node& node) { return node.type == "event.load"; });
}

bool isKeyPage(const Graph& graph)
{
    return std::ranges::any_of(graph.nodes, [](const Node& node) {
        return node.type == "event.key" || node.type == "event.control";
    });
}

std::string controlOfPage(const Graph& graph, const input::Profile& profile)
{
    for (const Node& node : graph.nodes) {
        const std::string named = textIn(node, "control");
        if (!named.empty()) {
            return named;
        }
    }
    for (const Node& node : graph.nodes) {
        if (node.type != "event.key") {
            continue;
        }
        const std::string key = textIn(node, "key");
        if (!key.empty() && controlOf(profile, key) != nullptr) {
            return key;
        }
    }
    return {};
}

std::string safe(std::string_view text)
{
    std::string made;
    for (const char c : text) {
        const bool bad = c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>'
                      || c == '|' || static_cast<unsigned char>(c) < 0x20;
        made.push_back(bad ? '_' : c);
    }
    while (!made.empty() && (made.back() == ' ' || made.back() == '.')) {
        made.pop_back();
    }
    while (!made.empty() && (made.front() == ' ' || made.front() == '.')) {
        made.erase(made.begin());
    }
    return made.empty() ? std::string("Blueprint") : made;
}

Asset startAsset()
{
    Asset asset;
    asset.kind = AssetKind::Profile;
    asset.scope = Scope::Global;
    Graph canvas;
    canvas.id = "g1";
    canvas.kind = GraphKind::Event;
    Node node;
    node.id = "n1";
    node.type = "event.load";
    node.x = 40;
    node.y = 60;
    node.extra = nlohmann::json::object();
    canvas.nodes.push_back(std::move(node));
    asset.graphs.push_back(std::move(canvas));
    return asset;
}

Asset keyAsset(std::string_view control)
{
    Asset asset;
    asset.kind = AssetKind::Control;
    asset.control = std::string(control);
    Graph canvas;
    canvas.id = "g1";
    canvas.kind = GraphKind::Event;
    asset.graphs.push_back(std::move(canvas));
    return asset;
}

Asset libraryAsset(Graph graph)
{
    Asset asset;
    asset.kind = AssetKind::Library;
    asset.graphs.push_back(std::move(graph));
    return asset;
}

Asset globalAsset(std::string id, Graph graph)
{
    Asset asset;
    asset.kind = AssetKind::Profile;
    asset.scope = Scope::Global;
    graph.id = std::move(id);
    asset.graphs.push_back(std::move(graph));
    return asset;
}

bool loadProfile(const std::filesystem::path& folder, input::Profile& out)
{
    std::string text;
    if (!readText(folder / "profile.json", text)) {
        return false;
    }
    const input::LoadResult loaded = input::loadProfile(text);
    if (!loaded.ok()) {
        return false;
    }
    out = loaded.profile;
    return true;
}

std::string timestamp()
{
    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    return std::format("{:%Y%m%d-%H%M%S}", now);
}

std::filesystem::path statePathOf(const std::filesystem::path& folder)
{
    return folder / std::string(kStateFile);
}

bool uniqueDirectory(const std::filesystem::path& parent, std::string_view stem, std::filesystem::path& made,
                     std::string& problem)
{
    for (int attempt = 0; attempt < 100; ++attempt) {
        std::string name = std::string(stem) + ".backup-" + timestamp();
        if (attempt > 0) {
            name += "-" + std::to_string(attempt);
        }
        const std::filesystem::path where = parent / name;
        std::error_code failure;
        if (std::filesystem::exists(where, failure)) {
            continue;
        }
        failure.clear();
        std::filesystem::create_directory(where, failure);
        if (failure) {
            problem = "the backup folder cannot be made: " + utf8Of(where) + ": " + failure.message();
            return false;
        }
        made = where;
        return true;
    }
    problem = "the backup folder cannot be made: too many names are taken";
    return false;
}

bool copyInto(const std::filesystem::path& from, const std::filesystem::path& to, std::string& problem)
{
    std::error_code failure;
    if (!std::filesystem::exists(from, failure)) {
        return true;
    }
    std::filesystem::copy(from, to,
                          std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing,
                          failure);
    if (failure) {
        problem = "the backup could not be written: " + utf8Of(from) + ": " + failure.message();
        return false;
    }
    return true;
}

bool backUp(const std::filesystem::path& folder, const std::filesystem::path& target, std::string& problem)
{
    for (const std::string_view name :
         {"logic.gsbp", "library.gsbp", "logic.ts", "library.ts", "profile.json", "interfaces", "controls"}) {
        if (!copyInto(folder / std::string(name), target / std::string(name), problem)) {
            return false;
        }
    }
    return true;
}

void removeQuietly(const std::filesystem::path& path)
{
    std::error_code failure;
    std::filesystem::remove_all(path, failure);
}

bool writeText(const std::filesystem::path& path, std::string_view text)
{
    std::error_code failure;
    std::filesystem::create_directories(path.parent_path(), failure);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        return false;
    }
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    out.flush();
    return static_cast<bool>(out);
}

bool writeState(const std::filesystem::path& folder, std::string_view backup, std::string& problem)
{
    const nlohmann::json root{{"format", std::string(kStateFormat)},
                              {"version", kStateVersion},
                              {"migratedAt", timestamp()},
                              {"backup", std::string(backup)}};
    if (!writeText(statePathOf(folder), root.dump(2) + "\n")) {
        problem = "the migration record cannot be written";
        return false;
    }
    return true;
}

std::vector<Graph> takeGraphs(Asset& asset)
{
    std::vector<Graph> taken;
    for (Graph& graph : asset.graphs) {
        taken.push_back(std::move(graph));
    }
    return taken;
}

bool writeOne(const std::filesystem::path& folder, std::string_view name, const Asset& asset,
              MigrationState& state)
{
    const std::filesystem::path path = folder / pathOf(name);
    if (!writeText(path, writeAsset(asset))) {
        state.problems.push_back("the file cannot be written: " + std::string(name));
        return false;
    }
    state.written.push_back(std::string(name));
    return true;
}

}

MigrationState migrationState(const std::filesystem::path& folder)
{
    MigrationState state;
    std::error_code failure;
    if (!std::filesystem::is_directory(folder, failure)) {
        state.problem = "the profile folder cannot be read";
        return state;
    }
    std::string text;
    if (readText(statePathOf(folder), text)) {
        const nlohmann::json root = nlohmann::json::parse(text, nullptr, false);
        if (root.is_object() && root.value("format", std::string()) == kStateFormat
            && root.value("version", 0) == kStateVersion) {
            state.done = true;
            state.backup = root.value("backup", std::string());
        } else {
            state.problem = "the migration record cannot be read";
        }
    }
    bool oldFiles = std::filesystem::is_regular_file(folder / "logic.gsbp", failure);
    std::error_code listing;
    std::filesystem::directory_iterator entry(folder / "controls", listing);
    const std::filesystem::directory_iterator last;
    while (!oldFiles && !listing && entry != last) {
        if (entry->is_regular_file(listing) && entry->path().extension().string() == kExtension) {
            oldFiles = true;
            break;
        }
        entry.increment(listing);
    }
    state.needed = !state.done && oldFiles;
    return state;
}

MigrationState migrateProfile(const std::filesystem::path& folder)
{
    MigrationState state = migrationState(folder);
    if (!state.problem.empty() || state.done || !state.needed) {
        return state;
    }
    input::Profile profile;
    if (!loadProfile(folder, profile)) {
        state.problem = "profile.json cannot be read; nothing was moved";
        return state;
    }
    const std::filesystem::path parent =
        folder.parent_path().empty() ? std::filesystem::path(".") : folder.parent_path();
    const std::string stem = folder.filename().empty() ? std::string("profile") : utf8Of(folder.filename());
    std::filesystem::path backup;
    if (!uniqueDirectory(parent, stem, backup, state.problem)) {
        return state;
    }
    if (!backUp(folder, backup, state.problem)) {
        removeQuietly(backup);
        return state;
    }
    state.backup = utf8Of(backup.filename());

    std::string mainText;
    Asset main;
    if (readText(folder / "logic.gsbp", mainText)) {
        ReadResult read = readAsset(mainText);
        if (!read.asset) {
            state.problem = "logic.gsbp cannot be read: " + read.error + "; nothing was moved";
            removeQuietly(backup);
            return state;
        }
        main = std::move(*read.asset);
    }
    std::vector<Asset> fresh;
    std::map<std::string, Asset, std::less<>> keys;
    std::map<std::string, Asset, std::less<>> library;
    std::set<std::string, std::less<>> libraryNames;
    std::vector<Asset> loose;

    Asset variables;
    variables.kind = AssetKind::Library;
    variables.scope = Scope::Global;
    variables.variables = main.variables;
    for (Variable& variable : variables.variables) {
        variable.isPublic = true;
    }
    Asset start = startAsset();
    for (Graph& graph : takeGraphs(main)) {
        if (graph.kind == GraphKind::Function) {
            if (!graph.isPublic) {
                state.skipped.push_back("logic.gsbp: the function “" + graph.id + "” is private, so it moves as its own file");
                loose.push_back(globalAsset(graph.id, std::move(graph)));
                continue;
            }
            const std::string base = safe(graph.name.empty() ? graph.id : graph.name);
            std::string name = base;
            for (int number = 2; libraryNames.contains(name); ++number) {
                name = base + " " + std::to_string(number);
            }
            libraryNames.insert(name);
            library[name] = libraryAsset(std::move(graph));
            continue;
        }
        if (graph.kind != GraphKind::Event) {
            loose.push_back(globalAsset(graph.id, std::move(graph)));
            continue;
        }
        if (isKeyPage(graph)) {
            const std::string control = controlOfPage(graph, profile);
            if (control.empty()) {
                state.skipped.push_back("logic.gsbp: the page “" + graph.id + "” names no component, so it stays");
                loose.push_back(globalAsset(graph.id, std::move(graph)));
                continue;
            }
            auto found = keys.find(control);
            if (found == keys.end()) {
                found = keys.emplace(control, keyAsset(control)).first;
            }
            Graph& target = found->second.graphs.front();
            target.nodes.insert(target.nodes.end(), std::make_move_iterator(graph.nodes.begin()),
                                std::make_move_iterator(graph.nodes.end()));
            target.wires.insert(target.wires.end(), std::make_move_iterator(graph.wires.begin()),
                                std::make_move_iterator(graph.wires.end()));
            target.comments.insert(target.comments.end(), std::make_move_iterator(graph.comments.begin()),
                                   std::make_move_iterator(graph.comments.end()));
            continue;
        }
        if (isStartPage(graph)) {
            Graph& canvas = start.graphs.front();
            for (Node& node : graph.nodes) {
                if (node.type == "event.load") {
                    continue;
                }
                canvas.nodes.push_back(std::move(node));
            }
            canvas.wires.insert(canvas.wires.end(), std::make_move_iterator(graph.wires.begin()),
                                std::make_move_iterator(graph.wires.end()));
            canvas.comments.insert(canvas.comments.end(), std::make_move_iterator(graph.comments.begin()),
                                   std::make_move_iterator(graph.comments.end()));
            continue;
        }
        if (!graph.nodes.empty()) {
            loose.push_back(globalAsset(graph.id, std::move(graph)));
        }
    }
    fresh.push_back(std::move(variables));
    fresh.push_back(std::move(start));

    std::string libraryText;
    if (readText(folder / "library.gsbp", libraryText)) {
        ReadResult read = readAsset(libraryText);
        if (!read.asset) {
            state.problem = "library.gsbp cannot be read: " + read.error + "; nothing was moved";
            removeQuietly(backup);
            return state;
        }
        for (Graph& graph : takeGraphs(*read.asset)) {
            if (graph.kind != GraphKind::Function || !graph.isPublic) {
                state.skipped.push_back("library.gsbp: the function “" + graph.id + "” is not public, so it stays");
                continue;
            }
            const std::string base = safe(graph.name.empty() ? graph.id : graph.name);
            std::string name = base;
            for (int number = 2; libraryNames.contains(name); ++number) {
                name = base + " " + std::to_string(number);
            }
            libraryNames.insert(name);
            library[name] = libraryAsset(std::move(graph));
        }
    }

    std::vector<std::string> made;
    const std::string globalFolder = std::string(kGlobalFolder) + "/";
    const std::string keyFolder = std::string(kKeyFolder) + "/";
    const std::string libraryFolder = std::string(kLibraryFolder) + "/";
    const auto rollback = [&] {
        for (const std::string& name : made) {
            std::error_code failure;
            std::filesystem::remove(folder / pathOf(name), failure);
        }
        removeQuietly(folder / std::string(kGlobalFolder));
        removeQuietly(folder / std::string(kKeyFolder));
        removeQuietly(folder / std::string(kLibraryFolder));
        removeQuietly(folder / std::string(kLooseFolder));
    };
    const auto step = [&](std::string_view name, const Asset& asset) {
        if (!writeOne(folder, name, asset, state)) {
            rollback();
            return false;
        }
        made.emplace_back(name);
        return true;
    };
    if (!step(globalFolder + std::string(roleFileName(FileRole::Variables)) + std::string(kExtension), fresh[0])) {
        return state;
    }
    if (!step(globalFolder + std::string(roleFileName(FileRole::Start)) + std::string(kExtension), fresh[1])) {
        return state;
    }
    std::set<std::string, std::less<>> keyNames;
    for (auto& [control, asset] : keys) {
        const std::string base = keyFileStem(profile, control);
        std::string name = base;
        for (int number = 2; keyNames.contains(name); ++number) {
            name = base + " " + std::to_string(number);
        }
        keyNames.insert(name);
        if (!step(keyFolder + name + std::string(kExtension), asset)) {
            return state;
        }
    }
    for (auto& [name, asset] : library) {
        if (!step(libraryFolder + name + std::string(kExtension), asset)) {
            return state;
        }
    }
    for (Asset& asset : loose) {
        const std::string id = asset.graphs.empty() ? std::string("page") : asset.graphs.front().id;
        if (!step(std::string(kLooseFolder) + "/" + safe(id) + std::string(kExtension), asset)) {
            return state;
        }
        state.skipped.push_back("logic.gsbp: the page “" + id + "” has no place of its own yet, so it moves to "
                                + std::string(kLooseFolder));
    }
    if (!writeState(folder, state.backup, state.problem)) {
        rollback();
        return state;
    }
    std::error_code failure;
    std::filesystem::remove(folder / "logic.gsbp", failure);
    failure.clear();
    std::filesystem::remove(folder / "library.gsbp", failure);
    removeQuietly(folder / "controls");
    state.done = true;
    state.needed = false;
    return state;
}

bool restoreMigration(const std::filesystem::path& folder, std::string& problem)
{
    const MigrationState state = migrationState(folder);
    if (!state.done) {
        problem = "this profile was not migrated";
        return false;
    }
    if (state.backup.empty()) {
        problem = "the backup folder of this migration is not known";
        return false;
    }
    const std::filesystem::path parent =
        folder.parent_path().empty() ? std::filesystem::path(".") : folder.parent_path();
    const std::filesystem::path backup = parent / pathOf(state.backup);
    std::error_code failure;
    if (!std::filesystem::is_directory(backup, failure)) {
        problem = "the backup folder is gone: " + utf8Of(backup);
        return false;
    }
    if (!copyInto(backup, folder, problem)) {
        return false;
    }
    removeQuietly(folder / std::string(kGlobalFolder));
    removeQuietly(folder / std::string(kKeyFolder));
    removeQuietly(folder / std::string(kLibraryFolder));
    removeQuietly(folder / std::string(kLooseFolder));
    removeQuietly(statePathOf(folder));
    return true;
}

}