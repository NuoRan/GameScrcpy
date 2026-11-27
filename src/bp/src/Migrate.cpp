#include "gs/bp/Migrate.h"

#include "gs/bp/Asset.h"
#include "gs/bp/Context.h"
#include "gs/bp/Folder.h"

#include <gs/input/InputSource.h>
#include <gs/input/KeyHints.h>
#include <gs/input/Profile.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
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
constexpr std::string_view kStatePartial = "partial";
constexpr std::string_view kStateDone = "done";
constexpr std::size_t kMostBytes = std::size_t{4} << 20;
constexpr std::string_view kMainFile = "logic.gsbp";
constexpr std::string_view kControlsFolder = "controls";
constexpr std::string_view kProfileFile = "profile.json";

using Names = std::set<std::string, std::less<>>;
using FileMap = std::map<std::string, std::string, std::less<>>;

struct OldControl {
    std::string file;
    std::string control;
    std::string target;
    Asset asset;
};

struct Output {
    std::string file;
    Asset asset;
};

struct Plan {
    std::optional<Asset> main;
    std::vector<OldControl> controls;
    std::vector<Output> outputs;
    std::vector<std::string> removed;
};

std::string utf8Of(const std::filesystem::path& path)
{
    const std::u8string text = path.generic_u8string();
    return {text.begin(), text.end()};
}

std::filesystem::path pathOf(std::string_view utf8)
{
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(utf8.data()), utf8.size()));
}

bool pathExists(const std::filesystem::path& path)
{
    std::error_code failure;
    return std::filesystem::exists(path, failure);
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

bool copyFile(const std::filesystem::path& from, const std::filesystem::path& to)
{
    std::error_code failure;
    std::filesystem::create_directories(to.parent_path(), failure);
    failure.clear();
    std::filesystem::copy_file(from, to, std::filesystem::copy_options::overwrite_existing, failure);
    return !failure;
}

bool removeFile(const std::filesystem::path& path)
{
    std::error_code failure;
    std::filesystem::remove(path, failure);
    return !failure && !pathExists(path);
}

void removeIfEmpty(const std::filesystem::path& path)
{
    std::error_code failure;
    if (std::filesystem::is_directory(path, failure) && std::filesystem::is_empty(path, failure) && !failure) {
        std::filesystem::remove(path, failure);
    }
}

void removeQuietly(const std::filesystem::path& path)
{
    std::error_code failure;
    std::filesystem::remove_all(path, failure);
}

std::string timestamp()
{
    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    return std::format("{:%Y%m%d-%H%M%S}", now);
}

std::filesystem::path statePathOf(const std::filesystem::path& folder)
{
    return folder / pathOf(kStateFile);
}

std::filesystem::path cleanOf(const std::filesystem::path& folder)
{
    return folder.has_filename() ? folder : folder.parent_path();
}

std::filesystem::path parentOf(const std::filesystem::path& folder)
{
    const std::filesystem::path parent = cleanOf(folder).parent_path();
    return parent.empty() ? std::filesystem::path(".") : parent;
}

std::string startFile()
{
    return std::string(kGlobalFolder) + "/" + roleFileName(FileRole::Start) + std::string(kExtension);
}

std::string textIn(const nlohmann::json& data, std::string_view key)
{
    if (!data.is_object()) {
        return {};
    }
    const auto found = data.find(std::string(key));
    return found != data.end() && found->is_string() ? found->get<std::string>() : std::string();
}

std::vector<std::string> textsIn(const nlohmann::json& data, std::string_view key)
{
    std::vector<std::string> made;
    if (!data.is_object()) {
        return made;
    }
    const auto found = data.find(std::string(key));
    if (found == data.end() || !found->is_array()) {
        return made;
    }
    for (const nlohmann::json& item : *found) {
        if (item.is_string()) {
            made.push_back(item.get<std::string>());
        }
    }
    return made;
}

bool plainName(std::string_view name)
{
    return !name.empty() && name != "." && name != ".." && name.find_first_of("/\\:") == std::string_view::npos;
}

bool movedFileName(std::string_view file, std::string_view folder)
{
    if (!file.starts_with(folder) || file.size() <= folder.size() || file[folder.size()] != '/') {
        return false;
    }
    const std::string_view name = file.substr(folder.size() + 1);
    return plainName(name) && name.ends_with(kExtension);
}

bool removedFileName(std::string_view file)
{
    return file == kMainFile || movedFileName(file, kControlsFolder);
}

bool writtenFileName(std::string_view file)
{
    return movedFileName(file, kGlobalFolder) || movedFileName(file, kKeyFolder);
}

bool loadProfile(const std::filesystem::path& folder, input::Profile& out)
{
    std::string text;
    if (!readText(folder / pathOf(kProfileFile), text)) {
        return false;
    }
    const input::LoadResult loaded = input::loadProfile(text);
    if (!loaded.ok()) {
        return false;
    }
    out = loaded.profile;
    return true;
}

bool hasOldControls(const std::filesystem::path& folder)
{
    std::error_code failure;
    for (std::filesystem::directory_iterator entry(folder / pathOf(kControlsFolder), failure), last;
         !failure && entry != last; entry.increment(failure)) {
        std::error_code kind;
        if (entry->is_regular_file(kind) && utf8Of(entry->path().extension()) == kExtension) {
            return true;
        }
    }
    return false;
}

std::vector<std::string> namesIn(const std::filesystem::path& folder)
{
    std::vector<std::string> names;
    std::error_code failure;
    for (std::filesystem::directory_iterator entry(folder, failure), last; !failure && entry != last;
         entry.increment(failure)) {
        names.push_back(utf8Of(entry->path().filename()));
    }
    return names;
}

bool knownControl(const input::Profile& profile, std::string_view id)
{
    return !id.empty() && std::ranges::any_of(profile.controls,
                                              [id](const input::Control& control) { return control.id == id; });
}

std::string controlOfKey(const input::Profile& profile, std::string_view key)
{
    const std::optional<input::Chord> chord = input::parseChord(key);
    if (!chord) {
        return {};
    }
    for (const input::KeyHint& hint :
         input::keyHints(profile, input::ScreenGeometry{.width = 1.0, .height = 1.0}, std::nullopt, true)) {
        if (hint.control >= profile.controls.size()) {
            continue;
        }
        for (const input::HintKey& each : hint.keys) {
            if (each.input == *chord) {
                return profile.controls[hint.control].id;
            }
        }
    }
    return {};
}

bool listensForKeys(const Graph& graph)
{
    return graph.kind == GraphKind::Event && std::ranges::any_of(graph.nodes, [](const Node& node) {
               return node.type == "event.key" || node.type == "event.control";
           });
}

std::string controlOfPage(const Graph& graph, const input::Profile& profile)
{
    for (const Node& node : graph.nodes) {
        if (node.type == "event.control" && knownControl(profile, textIn(node.data, "control"))) {
            return textIn(node.data, "control");
        }
    }
    for (const Node& node : graph.nodes) {
        if (node.type == "event.key" && textIn(node.data, "keyVariable").empty()) {
            std::string control = controlOfKey(profile, textIn(node.data, "key"));
            if (!control.empty()) {
                return control;
            }
        }
    }
    for (const Node& node : graph.nodes) {
        if (knownControl(profile, textIn(node.data, "control"))) {
            return textIn(node.data, "control");
        }
    }
    return {};
}

std::string titleOf(const Graph& graph)
{
    return graph.name.empty() ? graph.id : graph.name;
}

void collectNested(const Asset& asset, const Graph& graph, Names& into)
{
    for (const Node& node : graph.nodes) {
        if (node.type != "graph.collapsed") {
            continue;
        }
        const Graph* nested = findGraph(asset, textIn(node.data, "graph"));
        if (nested != nullptr && nested->kind == GraphKind::Collapsed && into.insert(nested->id).second) {
            collectNested(asset, *nested, into);
        }
    }
}

bool namesType(std::string_view text, std::string_view head, std::string_view id)
{
    const std::string wanted = std::string(head) + std::string(id);
    for (std::size_t at = text.find(wanted); at != std::string_view::npos; at = text.find(wanted, at + 1)) {
        const std::size_t end = at + wanted.size();
        if (end == text.size()) {
            return true;
        }
        const auto next = static_cast<unsigned char>(text[end]);
        if (std::isalnum(next) == 0 && next != '_' && next != '-') {
            return true;
        }
    }
    return false;
}

bool typeNamesOwn(const Asset& asset, std::string_view text)
{
    return std::ranges::any_of(asset.structs,
                               [text](const StructDef& each) { return namesType(text, "struct:", each.id); })
        || std::ranges::any_of(asset.enums, [text](const EnumDef& each) { return namesType(text, "enum:", each.id); });
}

bool jsonNamesOwn(const Asset& asset, const nlohmann::json& value)
{
    if (value.is_string()) {
        return typeNamesOwn(asset, value.get_ref<const std::string&>());
    }
    if (value.is_object() || value.is_array()) {
        for (const nlohmann::json& item : value) {
            if (jsonNamesOwn(asset, item)) {
                return true;
            }
        }
    }
    return false;
}

bool paramsNameOwn(const Asset& asset, const std::vector<Param>& params)
{
    return std::ranges::any_of(params, [&asset](const Param& param) { return typeNamesOwn(asset, param.type); });
}

const Node* customEventOf(const Asset& asset, std::string_view key, const Graph** owner)
{
    for (const Graph& graph : asset.graphs) {
        for (const Node& node : graph.nodes) {
            if (node.type == "event.custom" && (node.id == key || textIn(node.data, "name") == key)) {
                *owner = &graph;
                return &node;
            }
        }
    }
    return nullptr;
}

void retarget(Node& node, const FileMap& moved)
{
    if (node.type != "call.blueprint" && node.type != "call.library" && node.type != "call.macro") {
        return;
    }
    const auto found = moved.find(textIn(node.data, "file"));
    if (found != moved.end()) {
        node.data["file"] = found->second;
    }
}

class MainRewrite
{
public:
    MainRewrite(Asset& main, const FileMap& graphFile, const FileMap& moved, MigrationState& state)
        : m_main(main), m_original(main), m_graphFile(graphFile), m_moved(moved), m_state(state)
    {
    }

    bool run()
    {
        for (Graph& graph : m_main.graphs) {
            const std::string here = fileOf(graph.id);
            for (Node& node : graph.nodes) {
                retarget(node, m_moved);
                if (here != m_start && !keepsTogether(graph, node)) {
                    return false;
                }
                if (!rewrite(graph, node, here)) {
                    return false;
                }
            }
        }
        for (Variable& variable : m_main.variables) {
            variable.isPublic = true;
        }
        for (Graph& graph : m_main.graphs) {
            if (graph.kind == GraphKind::Function && !graph.name.empty()) {
                graph.isPublic = true;
            }
            for (Node& node : graph.nodes) {
                if (m_publicEvents.contains(node.id)) {
                    node.data["public"] = true;
                }
            }
        }
        return true;
    }

private:
    std::string fileOf(std::string_view graph) const
    {
        const auto found = m_graphFile.find(graph);
        return found == m_graphFile.end() ? m_start : found->second;
    }

    bool refuse(const Graph& graph, std::string_view why)
    {
        m_state.problem = "the page “" + titleOf(graph) + "” " + std::string(why) + "; nothing was moved";
        return false;
    }

    bool keepsTogether(const Graph& graph, const Node& node)
    {
        if (jsonNamesOwn(m_original, node.data) || jsonNamesOwn(m_original, node.values)) {
            return refuse(graph, "uses a type made in logic.gsbp, which a key file cannot see");
        }
        const std::string& type = node.type;
        if ((type == "struct.make" || type == "struct.break" || type == "struct.setMembers")
            && findStruct(m_original, textIn(node.data, "struct")) != nullptr) {
            return refuse(graph, "uses a structure made in logic.gsbp, which a key file cannot see");
        }
        if (type == "enum.value" && findEnum(m_original, textIn(node.data, "enum")) != nullptr) {
            return refuse(graph, "uses an enumeration made in logic.gsbp, which a key file cannot see");
        }
        if (type.starts_with("dispatcher.") && findDispatcher(m_original, textIn(node.data, "dispatcher")) != nullptr) {
            return refuse(graph, "uses an event dispatcher of logic.gsbp, which a key file cannot see");
        }
        if (type == "call.macro") {
            const std::string file = textIn(node.data, "file");
            const Graph* macro = findGraph(m_original, textIn(node.data, "macro"));
            if ((file.empty() || file == kMainFile) && macro != nullptr && macro->kind == GraphKind::Macro) {
                return refuse(graph, "uses a macro of logic.gsbp, which a key file cannot see");
            }
        }
        if (type.starts_with("machine.") || type.starts_with("state.")) {
            return refuse(graph, "uses a state machine of logic.gsbp, which a key file cannot see");
        }
        if (type == "event.key" && !textIn(node.data, "keyVariable").empty()) {
            return refuse(graph, "takes its key from a variable of logic.gsbp, which a key file cannot see");
        }
        if (type == "delegate.create") {
            const std::string target = textIn(node.data, "target");
            std::string there;
            if (target.starts_with("function:")) {
                const Graph* function = findGraph(m_original, std::string_view(target).substr(9));
                if (function != nullptr) {
                    there = fileOf(function->id);
                }
            } else if (target.starts_with("event:")) {
                const Graph* owner = nullptr;
                if (customEventOf(m_original, std::string_view(target).substr(6), &owner) != nullptr) {
                    there = fileOf(owner->id);
                }
            }
            if (!there.empty() && there != fileOf(graph.id)) {
                return refuse(graph, "makes a delegate of something that ends up in another file");
            }
        }
        return true;
    }

    bool rewrite(const Graph& graph, Node& node, const std::string& here)
    {
        if (node.type == "var.get" || node.type == "var.set") {
            return sharedVariable(graph, node, here);
        }
        if (node.type == "call.function") {
            return crossFunction(graph, node, here);
        }
        if (node.type == "call.event") {
            return crossEvent(graph, node, here);
        }
        if (node.type == "delegate.create") {
            const std::string target = textIn(node.data, "target");
            if (target.starts_with("event:")) {
                const Graph* owner = nullptr;
                if (customEventOf(m_original, std::string_view(target).substr(6), &owner) != nullptr
                    && fileOf(owner->id) != here) {
                    return refuse(graph, "makes a delegate of an event that ends up in another file");
                }
            }
        }
        return true;
    }

    bool sharedVariable(const Graph& graph, Node& node, const std::string& here)
    {
        const std::string id = textIn(node.data, "variable");
        if (id.empty() || here == m_start
            || std::ranges::any_of(graph.locals, [&id](const Variable& local) { return local.id == id; })) {
            return true;
        }
        const auto found = std::ranges::find(m_original.variables, id, &Variable::id);
        if (found == m_original.variables.end()) {
            return true;
        }
        if (!validName(found->name)) {
            return refuse(graph, "uses the variable “" + id + "”, which has no name another file can use");
        }
        if (typeNamesOwn(m_original, found->type)) {
            return refuse(graph, "uses the variable “" + found->name + "”, whose type is made in logic.gsbp");
        }
        node.data.erase("variable");
        node.data["blueprintVar"] = blueprintVariableRef(m_start, id);
        return true;
    }

    bool crossFunction(const Graph& graph, Node& node, const std::string& here)
    {
        const Graph* target = findGraph(m_original, textIn(node.data, "function"));
        if (target == nullptr || target->kind != GraphKind::Function || fileOf(target->id) == here) {
            return true;
        }
        if (target->name.empty()) {
            return refuse(graph, "calls a function that has no name");
        }
        const auto sameName = std::ranges::count_if(m_original.graphs, [target](const Graph& each) {
            return each.kind == GraphKind::Function && each.name == target->name;
        });
        if (sameName > 1) {
            return refuse(graph, "calls the function “" + target->name + "”, and logic.gsbp has more than one by that name");
        }
        if (paramsNameOwn(m_original, target->inputs) || paramsNameOwn(m_original, target->outputs)) {
            return refuse(graph, "calls the function “" + target->name + "”, whose inputs or outputs use a type made in "
                                 "logic.gsbp");
        }
        node.type = "call.blueprint";
        node.data.erase("function");
        node.data["file"] = fileOf(target->id);
        node.data["name"] = target->name;
        return true;
    }

    bool crossEvent(const Graph& graph, Node& node, const std::string& here)
    {
        const Graph* owner = nullptr;
        const Node* event = findNode(m_original, textIn(node.data, "event"), &owner);
        if (event == nullptr || event->type != "event.custom" || owner == nullptr) {
            return true;
        }
        const std::string there = fileOf(owner->id);
        if (there == here) {
            return true;
        }
        const std::string name = textIn(event->data, "name");
        if (name.empty()) {
            return refuse(graph, "calls an event that has no name");
        }
        std::size_t sameName = 0;
        for (const Graph& each : m_original.graphs) {
            if (fileOf(each.id) != there) {
                continue;
            }
            sameName += static_cast<std::size_t>(std::ranges::count_if(each.nodes, [&name](const Node& other) {
                return other.type == "event.custom" && textIn(other.data, "name") == name;
            }));
        }
        if (sameName > 1) {
            return refuse(graph, "calls the event “" + name + "”, and its file has more than one by that name");
        }
        if (jsonNamesOwn(m_original, event->data)) {
            return refuse(graph, "calls the event “" + name + "”, whose inputs use a type made in logic.gsbp");
        }
        m_publicEvents.insert(event->id);
        node.type = "call.blueprint";
        node.data.erase("event");
        node.data["file"] = there;
        node.data["name"] = name;
        return true;
    }

    Asset& m_main;
    const Asset m_original;
    const FileMap& m_graphFile;
    const FileMap& m_moved;
    MigrationState& m_state;
    const std::string m_start = startFile();
    Names m_publicEvents;
};

bool readSources(const std::filesystem::path& folder, Plan& plan, MigrationState& state)
{
    const std::filesystem::path mainPath = folder / pathOf(kMainFile);
    if (pathExists(mainPath)) {
        std::string text;
        if (!readText(mainPath, text)) {
            state.problem = "logic.gsbp cannot be read; nothing was moved";
            return false;
        }
        ReadResult read = readAsset(text);
        if (!read.asset) {
            state.problem = "logic.gsbp cannot be read: " + read.error + "; nothing was moved";
            return false;
        }
        if (read.asset->kind != AssetKind::Profile) {
            state.problem = "logic.gsbp is not the logic of a profile; nothing was moved";
            return false;
        }
        plan.main = std::move(*read.asset);
        plan.removed.emplace_back(kMainFile);
    }
    std::vector<std::filesystem::path> paths;
    std::error_code listing;
    for (std::filesystem::directory_iterator entry(folder / pathOf(kControlsFolder), listing), last;
         !listing && entry != last; entry.increment(listing)) {
        std::error_code kind;
        if (entry->is_regular_file(kind) && utf8Of(entry->path().extension()) == kExtension) {
            paths.push_back(entry->path());
        }
    }
    std::ranges::sort(paths, [](const std::filesystem::path& left, const std::filesystem::path& right) {
        return left.generic_u8string() < right.generic_u8string();
    });
    for (const std::filesystem::path& path : paths) {
        const std::string name = utf8Of(path.filename());
        const std::string file = std::string(kControlsFolder) + "/" + name;
        std::string text;
        if (!readText(path, text)) {
            state.problem = file + " cannot be read; nothing was moved";
            return false;
        }
        ReadResult read = readAsset(text);
        if (!read.asset) {
            state.problem = file + " cannot be read: " + read.error + "; nothing was moved";
            return false;
        }
        if (read.asset->kind != AssetKind::Control) {
            state.problem = file + " is not the blueprint of a component; nothing was moved";
            return false;
        }
        OldControl old;
        old.file = file;
        old.control = name.substr(0, name.size() - kExtension.size());
        old.asset = std::move(*read.asset);
        old.asset.control = old.control;
        old.asset.scope = Scope::Local;
        plan.controls.push_back(std::move(old));
        plan.removed.push_back(file);
    }
    return true;
}

std::string userOfOldFiles(const std::filesystem::path& folder, const Names& removed)
{
    std::error_code failure;
    for (std::filesystem::recursive_directory_iterator entry(folder, failure), last; !failure && entry != last;
         entry.increment(failure)) {
        std::error_code kind;
        if (!entry->is_regular_file(kind)) {
            continue;
        }
        std::error_code relative;
        const std::string file = utf8Of(std::filesystem::relative(entry->path(), folder, relative));
        const std::string extension = utf8Of(entry->path().extension());
        if (relative || removed.contains(file)
            || (extension != kExtension && extension != ".ts" && extension != ".js")) {
            continue;
        }
        std::string text;
        if (!readText(entry->path(), text)) {
            continue;
        }
        if (extension != kExtension) {
            if (std::ranges::any_of(removed, [&text](const std::string& old) { return text.find(old) != std::string::npos; })) {
                return file;
            }
            continue;
        }
        const ReadResult read = readAsset(text);
        if (!read.asset) {
            continue;
        }
        for (const Graph& graph : read.asset->graphs) {
            for (const Node& node : graph.nodes) {
                if (removed.contains(textIn(node.data, "file"))) {
                    return file;
                }
            }
        }
    }
    return {};
}

bool makeBackupFolder(const std::filesystem::path& folder, std::filesystem::path& made, std::string& problem)
{
    const std::filesystem::path parent = parentOf(folder);
    std::string stem = utf8Of(cleanOf(folder).filename());
    if (stem.empty()) {
        stem = "profile";
    }
    const std::string base = "." + stem + ".backup-" + timestamp();
    for (int attempt = 0; attempt < 100; ++attempt) {
        const std::filesystem::path where = parent / pathOf(attempt == 0 ? base : base + "-" + std::to_string(attempt));
        if (pathExists(where)) {
            continue;
        }
        std::error_code failure;
        const bool created = std::filesystem::create_directory(where, failure);
        if (failure) {
            problem = "the backup folder cannot be made: " + utf8Of(where) + ": " + failure.message();
            return false;
        }
        if (created) {
            made = where;
            return true;
        }
    }
    problem = "the backup folder cannot be made: too many names are taken";
    return false;
}

bool writeRecord(const std::filesystem::path& folder, std::string_view status, const MigrationState& state)
{
    nlohmann::json root = nlohmann::json::object();
    root["format"] = std::string(kStateFormat);
    root["version"] = kStateVersion;
    root["state"] = std::string(status);
    root["migratedAt"] = timestamp();
    root["backup"] = state.backup;
    root["written"] = state.written;
    root["removed"] = state.removed;
    root["noticeSeen"] = state.noticeSeen;
    return writeText(statePathOf(folder),
                     root.dump(2, ' ', false, nlohmann::json::error_handler_t::replace) + "\n");
}

void forget(MigrationState& state)
{
    state.backup.clear();
    state.written.clear();
    state.removed.clear();
}

bool putBack(const std::filesystem::path& folder, const std::filesystem::path& backup,
             const std::vector<std::string>& files)
{
    bool all = true;
    for (const std::string& file : files) {
        if (!copyFile(backup / pathOf(file), folder / pathOf(file))) {
            all = false;
        }
    }
    return all;
}

void dropWritten(const std::filesystem::path& folder, const std::vector<Output>& outputs, std::size_t count)
{
    for (std::size_t index = 0; index < count && index < outputs.size(); ++index) {
        static_cast<void>(removeFile(folder / pathOf(outputs[index].file)));
    }
    removeIfEmpty(folder / pathOf(kKeyFolder));
    removeIfEmpty(folder / pathOf(kGlobalFolder));
}

void commit(const std::filesystem::path& folder, const Plan& plan, MigrationState& state)
{
    std::filesystem::path backup;
    if (!makeBackupFolder(folder, backup, state.problem)) {
        return;
    }
    for (const std::string& file : plan.removed) {
        if (!copyFile(folder / pathOf(file), backup / pathOf(file))) {
            removeQuietly(backup);
            state.problem = "the backup of " + file + " cannot be written; nothing was moved";
            return;
        }
    }
    static_cast<void>(copyFile(folder / pathOf(kProfileFile), backup / pathOf(kProfileFile)));
    state.backup = utf8Of(backup.filename());
    for (const Output& output : plan.outputs) {
        state.written.push_back(output.file);
    }
    state.removed = plan.removed;
    if (!writeRecord(folder, kStatePartial, state)) {
        static_cast<void>(removeFile(statePathOf(folder)));
        removeQuietly(backup);
        forget(state);
        state.problem = "the migration record cannot be written; nothing was moved";
        return;
    }
    for (std::size_t index = 0; index < plan.outputs.size(); ++index) {
        const Output& output = plan.outputs[index];
        if (!writeText(folder / pathOf(output.file), writeAsset(output.asset))) {
            dropWritten(folder, plan.outputs, index + 1);
            static_cast<void>(removeFile(statePathOf(folder)));
            removeQuietly(backup);
            forget(state);
            state.problem = output.file + " cannot be written; nothing was moved";
            return;
        }
    }
    for (std::size_t index = 0; index < plan.removed.size(); ++index) {
        const std::string& file = plan.removed[index];
        if (removeFile(folder / pathOf(file))) {
            continue;
        }
        const std::vector<std::string> gone(plan.removed.begin(), plan.removed.begin() + static_cast<std::ptrdiff_t>(index));
        if (!putBack(folder, backup, gone)) {
            state.problem = file + " cannot be removed, and the files removed before it are still in the backup "
                            + state.backup + "; undo the migration to finish putting them back";
            return;
        }
        dropWritten(folder, plan.outputs, plan.outputs.size());
        static_cast<void>(removeFile(statePathOf(folder)));
        removeQuietly(backup);
        forget(state);
        state.problem = file + " cannot be removed; nothing was moved";
        return;
    }
    removeIfEmpty(folder / pathOf(kControlsFolder));
    if (!writeRecord(folder, kStateDone, state)) {
        state.problems.emplace_back("the migration record cannot be marked finished");
    }
    state.done = true;
    state.needed = false;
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
        const auto version = root.is_object() ? root.find("version") : root.end();
        const bool known = root.is_object() && textIn(root, "format") == kStateFormat && version != root.end()
                        && version->is_number_integer() && version->get<int>() == kStateVersion;
        state.backup = textIn(root, "backup");
        state.written = textsIn(root, "written");
        state.removed = textsIn(root, "removed");
        if (root.is_object()) {
            const auto seen = root.find("noticeSeen");
            state.noticeSeen = seen != root.end() && seen->is_boolean() && seen->get<bool>();
        }
        if (!known || !plainName(state.backup) || !std::ranges::all_of(state.written, writtenFileName)
            || !std::ranges::all_of(state.removed, removedFileName)) {
            forget(state);
            state.problem = "the migration record cannot be read";
            return state;
        }
        if (textIn(root, "state") == kStateDone) {
            state.done = true;
        } else {
            state.partial = true;
            state.problem = "an earlier migration of this profile stopped half way; undo it to get the old files back";
        }
        return state;
    }
    state.needed = pathExists(folder / pathOf(kMainFile)) || hasOldControls(folder);
    return state;
}

bool planMigration(const std::filesystem::path& folder, MigrationState& state, Plan& plan)
{
    if (!state.problem.empty() || state.done || !state.needed) {
        return false;
    }
    input::Profile profile;
    if (!loadProfile(folder, profile)) {
        state.problem = "profile.json cannot be read; nothing was moved";
        return false;
    }
    if (!readSources(folder, plan, state)) {
        return false;
    }
    const Names removed(plan.removed.begin(), plan.removed.end());
    if (const std::string user = userOfOldFiles(folder, removed); !user.empty()) {
        state.problem = user + " uses logic.gsbp or a blueprint in controls, and would stop working; nothing was moved";
        return false;
    }
    const std::string start = startFile();
    if (plan.main && pathExists(folder / pathOf(start))) {
        state.problem = start + " already exists; nothing was moved";
        return false;
    }
    std::vector<std::string> taken = namesIn(folder / pathOf(kKeyFolder));
    FileMap moved;
    if (plan.main) {
        moved.emplace(std::string(kMainFile), start);
    }
    for (OldControl& old : plan.controls) {
        const std::string name = fileNameFor(keyFileStem(profile, old.control), taken);
        taken.push_back(name);
        old.target = std::string(kKeyFolder) + "/" + name;
        moved.emplace(old.file, old.target);
    }
    FileMap graphFile;
    std::vector<std::pair<std::string, std::string>> keyFiles;
    if (plan.main) {
        for (const Graph& graph : plan.main->graphs) {
            if (!listensForKeys(graph)) {
                continue;
            }
            const std::string control = controlOfPage(graph, profile);
            if (control.empty()) {
                state.problem = "the page “" + titleOf(graph)
                              + "” listens for keys that no component uses, so no key file can hold it; nothing was "
                                "moved";
                return false;
            }
            auto at = std::ranges::find(keyFiles, control, &std::pair<std::string, std::string>::first);
            if (at == keyFiles.end()) {
                const std::string name = fileNameFor(keyFileStem(profile, control), taken);
                taken.push_back(name);
                keyFiles.emplace_back(control, std::string(kKeyFolder) + "/" + name);
                at = std::prev(keyFiles.end());
                if (std::ranges::any_of(plan.controls,
                                        [&control](const OldControl& old) { return old.control == control; })) {
                    state.skipped.push_back("the component “" + control
                                            + "” already had a blueprint of its own, so its pages from logic.gsbp are "
                                              "in "
                                            + at->second);
                }
            }
            graphFile[graph.id] = at->second;
            Names nested;
            collectNested(*plan.main, graph, nested);
            for (const std::string& id : nested) {
                graphFile[id] = at->second;
            }
        }
        MainRewrite rewrite(*plan.main, graphFile, moved, state);
        if (!rewrite.run()) {
            return false;
        }
        Asset global = *plan.main;
        global.kind = AssetKind::Profile;
        global.scope = Scope::Global;
        global.control.clear();
        std::erase_if(global.graphs, [&graphFile](const Graph& graph) { return graphFile.contains(graph.id); });
        plan.outputs.push_back(Output{.file = start, .asset = std::move(global)});
        for (const auto& [control, file] : keyFiles) {
            Asset key;
            key.kind = AssetKind::Control;
            key.control = control;
            for (const Graph& graph : plan.main->graphs) {
                const auto found = graphFile.find(graph.id);
                if (found != graphFile.end() && found->second == file) {
                    key.graphs.push_back(graph);
                }
            }
            plan.outputs.push_back(Output{.file = file, .asset = std::move(key)});
        }
    }
    for (OldControl& old : plan.controls) {
        for (Graph& graph : old.asset.graphs) {
            for (Node& node : graph.nodes) {
                retarget(node, moved);
            }
        }
        plan.outputs.push_back(Output{.file = old.target, .asset = std::move(old.asset)});
    }
    return true;
}

MigrationState migrateProfile(const std::filesystem::path& folder)
{
    MigrationState state = migrationState(folder);
    Plan plan;
    if (!planMigration(folder, state, plan)) {
        return state;
    }
    commit(folder, plan, state);
    return state;
}

MigrationOfferView migrationPlan(const std::filesystem::path& folder)
{
    MigrationOfferView made;
    MigrationState state = migrationState(folder);
    Plan plan;
    if (!planMigration(folder, state, plan)) {
        made.needed = false;
        made.problem = state.problem;
        made.skipped = state.skipped;
        return made;
    }
    made.needed = true;
    for (const Output& output : plan.outputs) {
        made.written.push_back(output.file);
    }
    made.removed = plan.removed;
    made.skipped = state.skipped;
    return made;
}

bool restoreMigration(const std::filesystem::path& folder, std::string& problem)
{
    const MigrationState state = migrationState(folder);
    if (!state.done && !state.partial) {
        problem = state.problem.empty() ? std::string("this profile was not migrated") : state.problem;
        return false;
    }
    const std::filesystem::path backup = parentOf(folder) / pathOf(state.backup);
    std::error_code failure;
    if (!std::filesystem::is_directory(backup, failure)) {
        problem = "the backup folder is gone: " + utf8Of(backup);
        return false;
    }
    for (const std::string& file : state.removed) {
        const std::filesystem::path saved = backup / pathOf(file);
        if (!pathExists(saved)) {
            continue;
        }
        if (!copyFile(saved, folder / pathOf(file))) {
            problem = file + " cannot be put back from the backup";
            return false;
        }
    }
    std::string stuck;
    for (const std::string& file : state.written) {
        if (!removeFile(folder / pathOf(file))) {
            stuck += stuck.empty() ? file : ", " + file;
        }
    }
    removeIfEmpty(folder / pathOf(kKeyFolder));
    removeIfEmpty(folder / pathOf(kGlobalFolder));
    if (!stuck.empty()) {
        problem = "these files cannot be removed: " + stuck;
        return false;
    }
    if (!removeFile(statePathOf(folder))) {
        problem = "the migration record cannot be removed";
        return false;
    }
    problem.clear();
    return true;
}

bool renameMigratedFile(const std::filesystem::path& folder, std::string_view from, std::string_view to)
{
    const MigrationState state = migrationState(folder);
    if (!state.done || from == to || !writtenFileName(from) || !writtenFileName(to)) {
        return false;
    }
    const auto found = std::ranges::find(state.written, from);
    if (found == state.written.end()) {
        return false;
    }
    MigrationState next = state;
    *std::ranges::find(next.written, from) = std::string(to);
    return writeRecord(folder, kStateDone, next);
}

bool markMigrationNoticeSeen(const std::filesystem::path& folder)
{
    const MigrationState state = migrationState(folder);
    if (!state.done || state.noticeSeen) {
        return state.done;
    }
    MigrationState next = state;
    next.noticeSeen = true;
    return writeRecord(folder, kStateDone, next);
}

}
