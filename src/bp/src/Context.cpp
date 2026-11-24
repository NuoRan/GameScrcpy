#include "gs/bp/Context.h"

#include "CodeTypes.h"
#include "JsDoc.h"

#include "gs/bp/Api.h"
#include "gs/bp/Asset.h"
#include "gs/bp/Folder.h"
#include "gs/bp/Nodes.h"

#include <gs/input/InputSource.h>
#include <gs/input/KeyHints.h>
#include <gs/input/Profile.h>
#include <gs/tsstrip/Strip.h>
#include <gs/tsstrip/Tokens.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

namespace gs::bp {

namespace {

constexpr std::size_t kMostProfileBytes = std::size_t{1} << 20;
constexpr std::size_t kMostLibraryBytes = std::size_t{4} << 20;

std::string utf8Of(const std::filesystem::path& path)
{
    const std::u8string text = path.generic_u8string();
    return {text.begin(), text.end()};
}

std::filesystem::path pathOf(std::string_view utf8)
{
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(utf8.data()), utf8.size()));
}

bool readFile(const std::filesystem::path& path, std::size_t limit, std::string& out)
{
    std::error_code failure;
    const std::uintmax_t size = std::filesystem::file_size(path, failure);
    if (failure || size > limit) {
        return false;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return false;
    }
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}

std::string_view trimmed(std::string_view text)
{
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t' || text.front() == '\r')) {
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) {
        text.remove_suffix(1);
    }
    return text;
}

std::vector<std::string_view> splitLines(std::string_view text)
{
    std::vector<std::string_view> lines;
    std::size_t at = 0;
    while (at <= text.size()) {
        std::size_t end = text.find('\n', at);
        if (end == std::string_view::npos) {
            end = text.size();
        }
        lines.push_back(text.substr(at, end - at));
        at = end + 1;
    }
    return lines;
}

std::string keyText(const input::Chord& chord)
{
    std::string text;
    if ((chord.modifiers & input::modifier::kCtrl) != 0) {
        text += "Ctrl+";
    }
    if ((chord.modifiers & input::modifier::kShift) != 0) {
        text += "Shift+";
    }
    if ((chord.modifiers & input::modifier::kAlt) != 0) {
        text += "Alt+";
    }
    const std::string full = input::sourceName(chord.source);
    std::string_view name = full;
    constexpr std::string_view kMouse = "Mouse.";
    constexpr std::string_view kGamepad = "Gamepad.";
    if (name.starts_with(kMouse)) {
        name.remove_prefix(kMouse.size());
    } else if (name.starts_with(kGamepad)) {
        name.remove_prefix(kGamepad.size());
    } else if (name.size() == 4 && name.starts_with("Key")) {
        name.remove_prefix(3);
    } else if (name.size() == 6 && name.starts_with("Digit")) {
        name.remove_prefix(5);
    } else if (name.size() == 7 && name.starts_with("Numpad")) {
        name.remove_prefix(6);
    }
    text.append(name);
    return text;
}

std::vector<std::string> docLines(const std::vector<std::string_view>& lines, std::size_t before)
{
    return jsdoc::linesBefore(lines, before);
}

std::string sentenceOf(const std::vector<std::string>& doc)
{
    return jsdoc::sentence(doc);
}

std::string tagOf(const std::vector<std::string>& doc, std::string_view tag)
{
    return jsdoc::tag(doc, tag);
}

bool hasTag(const std::vector<std::string>& doc, std::string_view tag)
{
    return jsdoc::hasTag(doc, tag);
}

std::vector<std::string> wordsOf(std::string_view text)
{
    std::vector<std::string> words;
    std::size_t at = 0;
    while (at < text.size()) {
        while (at < text.size() && (text[at] == ' ' || text[at] == '\t')) {
            ++at;
        }
        const std::size_t start = at;
        while (at < text.size() && text[at] != ' ' && text[at] != '\t') {
            ++at;
        }
        if (at > start) {
            words.emplace_back(text.substr(start, at - start));
        }
    }
    return words;
}

struct ParamChunk {
    std::vector<tsstrip::CodeToken> tokens;
};

bool opensBracket(std::string_view text) noexcept
{
    return text == "(" || text == "[" || text == "{";
}

bool closesBracket(std::string_view text) noexcept
{
    return text == ")" || text == "]" || text == "}";
}

std::string returnTypeOf(std::string_view text)
{
    std::string type(text);
    constexpr std::string_view kPromise = "Promise<";
    if (type.starts_with(kPromise) && type.ends_with(">")) {
        type = type.substr(kPromise.size(), type.size() - kPromise.size() - 1);
    }
    if (type == "number") {
        return "float";
    }
    if (type == "string") {
        return "text";
    }
    if (type == "boolean") {
        return "bool";
    }
    return "any";
}

}

std::vector<External> codeLibraryFunctions(std::string_view typescript)
{
    std::vector<External> found;
    const tsstrip::Result stripped = tsstrip::strip(typescript, tsstrip::Offsets::Bytes);
    for (const tsstrip::Problem& problem : stripped.problems) {
        if (problem.code == tsstrip::ProblemCode::Syntax || problem.code == tsstrip::ProblemCode::Jsx) {
            return found;
        }
    }
    const std::vector<tsstrip::CodeToken> tokens = tsstrip::tokenize(typescript);
    const std::vector<std::string_view> lines = splitLines(typescript);
    std::size_t index = 0;
    int depth = 0;
    while (index < tokens.size()) {
        const tsstrip::CodeToken& token = tokens[index];
        if (depth == 0 && token.kind == tsstrip::TokenKind::Name && token.text == "export") {
            std::size_t at = index + 1;
            bool asynchronous = false;
            if (at < tokens.size() && tokens[at].kind == tsstrip::TokenKind::Name && tokens[at].text == "async") {
                asynchronous = true;
                ++at;
            }
            if (at + 1 < tokens.size() && tokens[at].kind == tsstrip::TokenKind::Name && tokens[at].text == "function"
                && tokens[at + 1].kind == tsstrip::TokenKind::Name) {
                const std::string name(tokens[at + 1].text);
                std::size_t open = at + 2;
                if (open < tokens.size() && tokens[open].text == "<") {
                    int angles = 0;
                    while (open < tokens.size()) {
                        if (tokens[open].text == "<") {
                            ++angles;
                        } else if (tokens[open].text == ">") {
                            --angles;
                            if (angles == 0) {
                                ++open;
                                break;
                            }
                        }
                        ++open;
                    }
                }
                if (open < tokens.size() && tokens[open].text == "(") {
                    std::vector<ParamChunk> chunks;
                    ParamChunk current;
                    int inner = 0;
                    std::size_t close = tokens.size();
                    for (std::size_t scan = open + 1; scan < tokens.size(); ++scan) {
                        const tsstrip::CodeToken& item = tokens[scan];
                        if (opensBracket(item.text)) {
                            ++inner;
                        } else if (closesBracket(item.text)) {
                            if (inner == 0) {
                                close = scan;
                                break;
                            }
                            --inner;
                        } else if (inner == 0 && item.text == ",") {
                            chunks.push_back(std::move(current));
                            current = ParamChunk{};
                            continue;
                        }
                        current.tokens.push_back(item);
                    }
                    if (!current.tokens.empty()) {
                        chunks.push_back(std::move(current));
                    }
                    const std::vector<std::string> doc = docLines(lines, token.line > 0 ? token.line - 1 : 0);
                    External entry;
                    entry.file = std::string(kCodeLibrary);
                    entry.name = name;
                    entry.kind = ExternalKind::Function;
                    entry.signature.latent = asynchronous;
                    entry.signature.pure = false;
                    entry.signature.description = sentenceOf(doc);
                    entry.signature.category = tagOf(doc, "@category");
                    entry.signature.displayName = tagOf(doc, "@displayName");
                    entry.signature.keywords = wordsOf(tagOf(doc, "@keywords"));
                    entry.signature.deprecated = hasTag(doc, "@deprecated");
                    entry.signature.deprecatedNote = tagOf(doc, "@deprecated");
                    bool optional = false;
                    std::size_t order = 0;
                    for (const ParamChunk& chunk : chunks) {
                        std::string parameter;
                        bool weak = false;
                        int local = 0;
                        const bool pattern = !chunk.tokens.empty()
                                          && (chunk.tokens.front().text == "{" || chunk.tokens.front().text == "[");
                        for (const tsstrip::CodeToken& item : chunk.tokens) {
                            if (opensBracket(item.text)) {
                                ++local;
                            } else if (closesBracket(item.text)) {
                                --local;
                            } else if (local == 0 && (item.text == "=" || item.text == "?")) {
                                weak = true;
                            }
                            if (!pattern && parameter.empty() && item.kind == tsstrip::TokenKind::Name) {
                                parameter = std::string(item.text);
                            }
                        }
                        if (parameter.empty()) {
                            parameter = "p" + std::to_string(order + 1);
                        }
                        optional = optional || weak;
                        Param input;
                        input.id = parameter;
                        input.name = parameter;
                        input.type = "any";
                        if (optional) {
                            input.extra = nlohmann::json{{"optional", true}};
                        }
                        entry.signature.inputs.push_back(std::move(input));
                        ++order;
                    }
                    std::string returned;
                    if (close + 1 < tokens.size() && tokens[close + 1].text == ":") {
                        for (std::size_t scan = close + 2; scan < tokens.size(); ++scan) {
                            const std::string_view piece = tokens[scan].text;
                            if (piece == "{" || piece == "=>" || piece == ";") {
                                break;
                            }
                            if (piece == "|" || piece == "&") {
                                returned.clear();
                                break;
                            }
                            returned += piece;
                        }
                    }
                    const bool promised = std::string_view(returned).starts_with("Promise<");
                    const bool waits = asynchronous || promised;
                    const bool askedPure = hasTag(doc, "@pure");
                    entry.signature.latent = waits;
                    entry.signature.pure = askedPure && !waits;
                    entry.signature.pureIgnored = askedPure && waits;
                    const std::string mapped = returned.empty() ? std::string("any") : returnTypeOf(returned);
                    Param result;
                    result.id = "result";
                    result.name = "result";
                    result.type = mapped;
                    entry.signature.outputs.push_back(std::move(result));
                    found.push_back(std::move(entry));
                    index = close < tokens.size() ? close + 1 : tokens.size();
                    continue;
                }
            }
        }
        if (opensBracket(token.text)) {
            ++depth;
        } else if (closesBracket(token.text)) {
            depth = std::max(0, depth - 1);
        }
        ++index;
    }
    return found;
}

namespace {

const Context& emptyContext()
{
    static const Context empty;
    return empty;
}

std::vector<Param> paramsOf(const nlohmann::json& data)
{
    std::vector<Param> params;
    const auto found = data.find("params");
    if (found == data.end() || !found->is_array()) {
        return params;
    }
    for (const nlohmann::json& item : *found) {
        if (!item.is_object()) {
            continue;
        }
        Param param;
        if (const auto id = item.find("id"); id != item.end() && id->is_string()) {
            param.id = id->get<std::string>();
        }
        if (const auto name = item.find("name"); name != item.end() && name->is_string()) {
            param.name = name->get<std::string>();
        }
        if (const auto type = item.find("type"); type != item.end() && type->is_string()) {
            param.type = type->get<std::string>();
        }
        if (const auto value = item.find("default"); value != item.end()) {
            param.defaultValue = *value;
        }
        for (const auto& [key, value] : item.items()) {
            if (key != "id" && key != "name" && key != "type" && key != "default") {
                if (param.extra.is_null()) {
                    param.extra = nlohmann::json::object();
                }
                param.extra[key] = value;
            }
        }
        params.push_back(std::move(param));
    }
    return params;
}

void readProfile(Context& context, const std::filesystem::path& folder)
{
    std::string text;
    if (!readFile(folder / "profile.json", kMostProfileBytes, text)) {
        return;
    }
    const input::LoadResult loaded = input::loadProfile(text);
    if (!loaded.ok()) {
        return;
    }
    std::vector<std::string> keys(loaded.profile.controls.size());
    for (const input::KeyHint& hint :
         input::keyHints(loaded.profile, input::ScreenGeometry{.width = 1.0, .height = 1.0}, std::nullopt)) {
        if (hint.control < keys.size() && keys[hint.control].empty() && !hint.keys.empty()) {
            keys[hint.control] = keyText(hint.keys.front().input);
        }
    }
    for (std::size_t at = 0; at < loaded.profile.controls.size(); ++at) {
        const input::Control& control = loaded.profile.controls[at];
        const std::size_t index = control.kind.index();
        std::string type = index < input::kControlTypeNames.size() ? std::string(input::kControlTypeNames[index])
                                                                   : std::string();
        if (!type.empty()) {
            type[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(type[0])));
        }
        context.controls.push_back({.id = control.id, .name = control.name, .type = type, .key = keys[at],
                                    .component = control.component, .settings = {}});
    }
    for (const input::Variable& variable : loaded.profile.vars) {
        const char* kind = std::holds_alternative<bool>(variable.initial)     ? "toggle"
                         : std::holds_alternative<double>(variable.initial) ? "number"
                                                                            : "text";
        context.vars.push_back({.id = variable.id, .name = variable.name, .kind = kind});
    }
}

void readResources(Context& context, const std::filesystem::path& folder)
{
    std::string text;
    if (!readFile(folder / "res" / "resources.json", kMostProfileBytes, text)) {
        return;
    }
    const nlohmann::json root = nlohmann::json::parse(text, nullptr, false);
    if (!root.is_object()) {
        return;
    }
    const auto items = [&root](std::string_view key) {
        std::vector<nlohmann::json> found;
        const auto list = root.find(std::string(key));
        if (list == root.end() || !list->is_array()) {
            return found;
        }
        for (const nlohmann::json& item : *list) {
            if (item.is_object()) {
                found.push_back(item);
            }
        }
        return found;
    };
    const auto value = [](const nlohmann::json& item, std::string_view key) {
        const auto found = item.find(std::string(key));
        return found != item.end() && found->is_string() ? found->get<std::string>() : std::string();
    };
    for (const nlohmann::json& item : items("templates")) {
        const std::string name = value(item, "name");
        if (name.empty()) {
            continue;
        }
        const std::string file = value(item, "file");
        const std::filesystem::path preview = file.empty() ? folder / "res" : folder / "res" / file;
        context.images.push_back({.name = name, .preview = preview.generic_string()});
    }
    for (const nlohmann::json& item : items("regions")) {
        const std::string name = value(item, "name");
        if (!name.empty()) {
            context.regions.push_back(name);
        }
    }
    for (const nlohmann::json& item : items("points")) {
        const std::string name = value(item, "name");
        if (!name.empty()) {
            context.points.push_back(name);
        }
    }
}

struct LoadedBlueprint {
    std::string file;
    Asset asset;
};

std::vector<LoadedBlueprint> readBlueprints(const std::filesystem::path& folder, std::string_view skip)
{
    std::vector<std::filesystem::path> paths;
    std::error_code failure;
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
    std::vector<LoadedBlueprint> loaded;
    for (const std::filesystem::path& path : paths) {
        std::error_code relativeFailure;
        const std::string relative = utf8Of(std::filesystem::relative(path, folder, relativeFailure));
        if (relativeFailure || relative == skip) {
            continue;
        }
        std::string text;
        if (!readFile(path, kMostLibraryBytes, text)) {
            continue;
        }
        ReadResult read = readAsset(text);
        if (!read.asset) {
            continue;
        }
        loaded.push_back({relative, std::move(*read.asset)});
    }
    return loaded;
}

void fillLatent(Context& context, const std::vector<LoadedBlueprint>& blueprints)
{
    for (const LoadedBlueprint& blueprint : blueprints) {
        if (blueprint.asset.kind == AssetKind::Interface) {
            continue;
        }
        for (External& item : context.external) {
            if (item.file != blueprint.file || item.kind != ExternalKind::Function) {
                continue;
            }
            for (const Graph& graph : blueprint.asset.graphs) {
                if (graph.kind == GraphKind::Function && graph.name == item.name) {
                    item.signature.latent = isLatentFunction(blueprint.asset, graph, context);
                    break;
                }
            }
        }
    }
}

void readMacros(Context& context, const std::vector<LoadedBlueprint>& blueprints)
{
    for (const LoadedBlueprint& blueprint : blueprints) {
        if (blueprint.file != kBlueprintLibrary) {
            continue;
        }
        for (const Graph& graph : blueprint.asset.graphs) {
            if (graph.kind == GraphKind::Macro) {
                context.macros.push_back(Macro{.file = blueprint.file, .graph = graph});
            }
        }
    }
}

void readBlueprintVariables(Context& context, const std::vector<LoadedBlueprint>& blueprints)
{
    for (const LoadedBlueprint& blueprint : blueprints) {
        if (blueprint.asset.scope == Scope::Global) {
            for (const Variable& variable : blueprint.asset.variables) {
                if (!variable.isPublic || variable.name.empty()) {
                    continue;
                }
                context.blueprintVars.push_back(
                    {.file = blueprint.file, .id = variable.id, .name = variable.name, .type = variable.type});
            }
        }
        if (blueprint.asset.kind == AssetKind::Control && !blueprint.asset.control.empty()
            && blueprint.file.starts_with(std::string(kKeyFolder) + "/")) {
            context.keyFiles.push_back({.file = blueprint.file, .control = blueprint.asset.control});
        }
    }
    std::sort(context.blueprintVars.begin(), context.blueprintVars.end(),
              [](const BlueprintVariable& left, const BlueprintVariable& right) {
                  return left.file == right.file ? left.id < right.id : left.file < right.file;
              });
    std::sort(context.keyFiles.begin(), context.keyFiles.end(), [](const KeyFile& left, const KeyFile& right) {
        return left.control == right.control ? left.file < right.file : left.control < right.control;
    });
}

void listInterfaces(Context& context, const std::filesystem::path& folder)
{
    std::error_code failure;
    std::filesystem::directory_iterator entry(folder / "interfaces", failure);
    const std::filesystem::directory_iterator last;
    std::vector<std::filesystem::path> paths;
    while (!failure && entry != last) {
        if (entry->is_regular_file(failure) && entry->path().extension().string() == kExtension) {
            paths.push_back(entry->path());
        }
        entry.increment(failure);
    }
    std::sort(paths.begin(), paths.end(), [](const std::filesystem::path& left, const std::filesystem::path& right) {
        return left.stem().generic_string() < right.stem().generic_string();
    });
    for (const std::filesystem::path& path : paths) {
        std::string text;
        if (!readFile(path, kMostLibraryBytes, text)) {
            continue;
        }
        ReadResult read = readAsset(text);
        if (!read.asset || read.asset->kind != AssetKind::Interface) {
            continue;
        }
        InterfaceInfo info;
        const std::u8string stem = path.stem().u8string();
        info.name.assign(reinterpret_cast<const char*>(stem.data()), stem.size());
        if (!validName(info.name)) {
            continue;
        }
        info.file = "interfaces/" + info.name + std::string(kExtension);
        for (const Graph& graph : read.asset->graphs) {
            if (graph.kind != GraphKind::Function || graph.name.empty()) {
                continue;
            }
            InterfaceFunction function;
            function.name = graph.name;
            function.inputs = graph.inputs;
            function.outputs = graph.outputs;
            function.description = graph.description;
            function.category = graph.category;
            info.functions.push_back(std::move(function));
        }
        context.interfaces.push_back(std::move(info));
    }
}

void readInterfaceImplementers(Context& context, const std::vector<LoadedBlueprint>& blueprints)
{
    for (const LoadedBlueprint& blueprint : blueprints) {
        if (blueprint.asset.kind != AssetKind::Control || blueprint.asset.interfaces.empty()) {
            continue;
        }
        const std::string control = blueprint.file.starts_with(std::string(kKeyFolder) + "/")
                                      ? blueprint.asset.control
                                      : ownControlOf(blueprint.file);
        if (control.empty()) {
            continue;
        }
        for (const std::string& name : blueprint.asset.interfaces) {
            const auto at = std::find_if(context.interfaces.begin(), context.interfaces.end(),
                                         [&name](const InterfaceInfo& info) { return info.name == name; });
            if (at == context.interfaces.end()
                || std::ranges::find(at->implementers, control) != at->implementers.end()) {
                continue;
            }
            at->implementers.push_back(control);
        }
    }
}

void listFiles(Context& context, const std::filesystem::path& folder)
{
    constexpr std::string_view kNames[] = {"logic", "library", "task", "component"};
    constexpr std::string_view kExtensions[] = {".ts", ".js", ".gsbp"};
    std::error_code failure;
    for (const std::string_view name : kNames) {
        for (const std::string_view extension : kExtensions) {
            const std::string file = std::string(name) + std::string(extension);
            if (std::filesystem::is_regular_file(folder / file, failure)) {
                context.files.push_back(file);
            }
            failure.clear();
        }
    }
    std::filesystem::directory_iterator entry(folder / "controls", failure);
    const std::filesystem::directory_iterator last;
    while (!failure && entry != last) {
        std::error_code kind;
        if (entry->is_regular_file(kind)) {
            const std::string extension = utf8Of(entry->path().extension());
            if (extension == ".ts" || extension == ".js" || extension == ".gsbp") {
                context.files.push_back("controls/" + utf8Of(entry->path().filename()));
            }
        }
        entry.increment(failure);
    }
    failure.clear();
    for (const std::string_view subfolder : {kKeyFolder, kGlobalFolder, kLibraryFolder}) {
        for (std::filesystem::directory_iterator each(folder / pathOf(subfolder), failure); !failure && each != last;
             each.increment(failure)) {
            std::error_code kind;
            if (each->is_regular_file(kind) && utf8Of(each->path().extension()) == kExtension) {
                context.files.push_back(std::string(subfolder) + "/" + utf8Of(each->path().filename()));
            }
        }
        failure.clear();
    }
    std::sort(context.files.begin(), context.files.end());
}

}

const InterfaceInfo* findInterface(const Context& context, std::string_view name) noexcept
{
    const auto found = std::find_if(context.interfaces.begin(), context.interfaces.end(),
                                    [name](const InterfaceInfo& info) { return info.name == name; });
    return found == context.interfaces.end() ? nullptr : &*found;
}

const InterfaceFunction* findInterfaceFunction(const InterfaceInfo& info, std::string_view name) noexcept
{
    const auto found = std::find_if(info.functions.begin(), info.functions.end(),
                                    [name](const InterfaceFunction& function) { return function.name == name; });
    return found == info.functions.end() ? nullptr : &*found;
}

std::string ownControlOf(std::string_view module)
{
    constexpr std::string_view kFolder = "controls/";
    if (!module.starts_with(kFolder)) {
        return {};
    }
    const std::string_view rest = module.substr(kFolder.size());
    const std::size_t dot = rest.rfind('.');
    if (rest.find('/') != std::string_view::npos || dot == std::string_view::npos || dot == 0) {
        return {};
    }
    return std::string(rest.substr(0, dot));
}

std::string blueprintVariableRef(std::string_view file, std::string_view id)
{
    return std::string(file) + kBlueprintVariableSeparator + std::string(id);
}

std::optional<std::pair<std::string, std::string>> blueprintVariableOf(std::string_view ref)
{
    const std::size_t bar = ref.rfind(kBlueprintVariableSeparator);
    if (bar == std::string_view::npos || bar == 0 || bar + 1 >= ref.size()) {
        return std::nullopt;
    }
    return std::pair<std::string, std::string>{std::string(ref.substr(0, bar)), std::string(ref.substr(bar + 1))};
}

std::vector<External> externalsOf(const Asset& asset, std::string_view file)
{
    std::vector<External> list;
    for (const Graph& graph : asset.graphs) {
        if (graph.kind != GraphKind::Function || !graph.isPublic || graph.name.empty()) {
            continue;
        }
        External item;
        item.file = std::string(file);
        item.name = graph.name;
        item.kind = ExternalKind::Function;
        item.signature.inputs = graph.inputs;
        item.signature.outputs = graph.outputs;
        item.signature.pure = graph.pure;
        item.signature.latent = isLatentFunction(asset, graph, emptyContext());
        item.signature.description = graph.description;
        item.signature.category = graph.category;
        list.push_back(std::move(item));
    }
    for (const Graph& graph : asset.graphs) {
        if (graph.kind != GraphKind::Event) {
            continue;
        }
        for (const Node& node : graph.nodes) {
            if (node.type != "event.custom" || !node.data.is_object()) {
                continue;
            }
            const auto open = node.data.find("public");
            if (open == node.data.end() || !open->is_boolean() || !open->get<bool>()) {
                continue;
            }
            const auto name = node.data.find("name");
            if (name == node.data.end() || !name->is_string() || name->get<std::string>().empty()) {
                continue;
            }
            External item;
            item.file = std::string(file);
            item.name = name->get<std::string>();
            item.kind = ExternalKind::Event;
            item.signature.inputs = paramsOf(node.data);
            list.push_back(std::move(item));
        }
    }
    return list;
}

void readComponentBase(Context& context, const std::filesystem::path& folder, std::string_view module)
{
    std::string text;
    if (!readFile(folder / pathOf(module), kMostLibraryBytes, text)) {
        return;
    }
    const ReadResult read = readAsset(text);
    if (!read.asset || read.asset->kind != AssetKind::Component) {
        return;
    }
    const std::string& base = read.asset->component.base;
    constexpr std::string_view kBuiltin = "builtin:";
    constexpr std::string_view kComponent = "component:";
    if (base.empty()) {
        return;
    }
    if (base.starts_with(kBuiltin)) {
        const std::string shape = base.substr(kBuiltin.size());
        if (shape == "none") {
            return;
        }
        if (context.api != nullptr && !context.api->interfaces.contains(shape)) {
            context.baseProblem = shape.empty() ? std::string("builtin:") : shape;
            return;
        }
        context.baseShape = shape;
        return;
    }
    if (base.starts_with(kComponent) && base.size() > kComponent.size()) {
        context.baseRef = base.substr(kComponent.size());
        return;
    }
    context.baseProblem = base;
}

std::shared_ptr<Context> readContext(const std::filesystem::path& folder, std::string_view module,
                                     std::shared_ptr<const Api> api, const Labels* labels)
{
    auto context = std::make_shared<Context>();
    context->api = std::move(api);
    context->labels = labels;
    context->fileName = std::string(module);
    context->ownControl = ownControlOf(module);
    if (context->ownControl.empty() && module.starts_with(std::string(kKeyFolder) + "/")) {
        context->ownControl = controlOfKeyFile(folder, module);
    }
    readProfile(*context, folder);
    readResources(*context, folder);
    std::string code;
    if (readFile(folder / std::string(kCodeLibrary), kMostLibraryBytes, code)) {
        context->external = codeLibraryFunctions(code);
        for (External& entry : codeDispatchers(code)) {
            context->external.push_back(std::move(entry));
        }
        readCodeTypes(*context, code);
    }
    readComponentBase(*context, folder, module);
    readCodeOverride(*context, folder);
    const std::vector<LoadedBlueprint> blueprints = readBlueprints(folder, module);
    for (const LoadedBlueprint& blueprint : blueprints) {
        if (blueprint.asset.kind == AssetKind::Interface) {
            continue;
        }
        std::vector<External> items = externalsOf(blueprint.asset, blueprint.file);
        context->external.insert(context->external.end(), std::make_move_iterator(items.begin()),
                                 std::make_move_iterator(items.end()));
    }
    fillLatent(*context, blueprints);
    readMacros(*context, blueprints);
    readBlueprintVariables(*context, blueprints);
    listInterfaces(*context, folder);
    readInterfaceImplementers(*context, blueprints);
    listFiles(*context, folder);
    return context;
}

const std::string& baseShapeOf(const Context& context) noexcept
{
    static const std::string kComponent = "Component";
    return context.baseShape.empty() ? kComponent : context.baseShape;
}

}
