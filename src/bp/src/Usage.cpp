#include "gs/bp/Usage.h"

#include "CodeTypes.h"

#include "gs/bp/Api.h"
#include "gs/bp/Nodes.h"
#include "gs/bp/References.h"
#include "gs/bp/Types.h"

#include "gs/tsstrip/Tokens.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>
#include <vector>

namespace gs::bp {

namespace {

constexpr std::size_t kMostFileBytes = std::size_t{4} << 20;
constexpr int kMostDepth = 12;

bool readFile(const std::filesystem::path& path, std::string& out)
{
    std::error_code failure;
    const std::uintmax_t size = std::filesystem::file_size(path, failure);
    if (failure || size > kMostFileBytes) {
        return false;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return false;
    }
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}

std::filesystem::path pathOf(std::string_view utf8)
{
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(utf8.data()), utf8.size()));
}

std::string utf8Of(const std::filesystem::path& path)
{
    const std::u8string text = path.generic_u8string();
    return {text.begin(), text.end()};
}

std::string dataText(const nlohmann::json& data, std::string_view key)
{
    if (!data.is_object()) {
        return {};
    }
    const auto found = data.find(std::string(key));
    if (found == data.end() || !found->is_string()) {
        return {};
    }
    return found->get<std::string>();
}

std::string valueText(const Node& node, std::string_view key)
{
    if (!node.values.is_object()) {
        return {};
    }
    const auto found = node.values.find(std::string(key));
    if (found == node.values.end() || !found->is_string()) {
        return {};
    }
    return found->get<std::string>();
}

void addName(std::vector<std::string>& into, const nlohmann::json& item)
{
    const std::string name = dataText(item, "name");
    if (!name.empty() && std::ranges::find(into, name) == into.end()) {
        into.push_back(name);
    }
}

void readNames(ResourceNames& names, const nlohmann::json& root)
{
    const auto items = [&root](std::string_view key, std::vector<std::string>& into) {
        const auto list = root.find(std::string(key));
        if (list == root.end() || !list->is_array()) {
            return;
        }
        for (const nlohmann::json& item : *list) {
            if (item.is_object()) {
                addName(into, item);
            }
        }
    };
    items("templates", names.templates);
    items("regions", names.regions);
    items("points", names.points);
    items("paths", names.paths);
    items("colors", names.colors);
}

std::string pinResourceKind(std::string_view type)
{
    const std::optional<Type> parsed = parseType(type);
    if (!parsed || parsed->container != Container::None) {
        return {};
    }
    switch (parsed->base) {
    case Base::Image:
        return std::string(kResourceTemplate);
    case Base::Region:
        return std::string(kResourceRegion);
    case Base::Point:
        return std::string(kResourcePoint);
    case Base::Color:
        return std::string(kResourceColor);
    case Base::Bool:
    case Base::Int:
    case Base::Float:
    case Base::Text:
    case Base::Key:
    case Base::Duration:
    case Base::Component:
    case Base::Any:
    case Base::Struct:
    case Base::Enum:
    case Base::Object:
        break;
    }
    return {};
}

std::string apiResourceKind(const TypeRef& type)
{
    if (type == nullptr) {
        return {};
    }
    if (isName(type, "TemplateName") || isName(type, "ImagePath")) {
        return std::string(kResourceTemplate);
    }
    if (isName(type, "RegionName")) {
        return std::string(kResourceRegion);
    }
    if (isName(type, "PointName")) {
        return std::string(kResourcePoint);
    }
    if (isName(type, "PathName")) {
        return std::string(kResourcePath);
    }
    if (isName(type, "ColorName") || isName(type, "HexColor")) {
        return std::string(kResourceColor);
    }
    if (type->kind == TypeNode::Kind::Union) {
        for (const TypeRef& item : type->items) {
            const std::string kind = apiResourceKind(item);
            if (!kind.empty()) {
                return kind;
            }
        }
    }
    return {};
}

const std::vector<TypeParam>& chosenParams(const ApiMember& member, const Node& node)
{
    if (node.data.is_object()) {
        const auto overload = node.data.find("overload");
        if (overload != node.data.end() && overload->is_number_integer()) {
            const auto index = overload->get<long long>();
            if (index >= 0 && static_cast<std::size_t>(index) < member.overloads.size()) {
                return member.overloads[static_cast<std::size_t>(index)];
            }
        }
    }
    return member.params;
}

bool skippedFolder(std::string_view name, int depth)
{
    if (name.empty() || name.starts_with('.') || name == "node_modules" || name == "types" || name == "res" ||
        name == "recordings") {
        return true;
    }
    return depth == 0 && name == "tests";
}

void filesInto(std::vector<std::string>& files, const std::filesystem::path& folder, std::string_view relative,
               int depth)
{
    if (depth > kMostDepth) {
        return;
    }
    std::error_code failure;
    std::filesystem::directory_iterator entry(relative.empty() ? folder : folder / pathOf(relative), failure);
    const std::filesystem::directory_iterator last;
    std::vector<std::string> names;
    for (; !failure && entry != last; entry.increment(failure)) {
        names.push_back(utf8Of(entry->path().filename()));
    }
    std::sort(names.begin(), names.end());
    for (const std::string& name : names) {
        const std::string path = relative.empty() ? name : std::string(relative) + "/" + name;
        std::error_code kind;
        const std::filesystem::path where = folder / pathOf(path);
        if (std::filesystem::is_directory(where, kind)) {
            if (!skippedFolder(name, depth)) {
                filesInto(files, folder, path, depth + 1);
            }
            continue;
        }
        if (!std::filesystem::is_regular_file(where, kind)) {
            continue;
        }
        if (name.ends_with(kExtension) || codeFileName(name)) {
            files.push_back(path);
        }
    }
}

std::string mainPageOf(const Asset& asset)
{
    for (const Graph& graph : asset.graphs) {
        if (graph.kind == GraphKind::Event) {
            return graph.id;
        }
    }
    return asset.graphs.empty() ? std::string() : asset.graphs.front().id;
}

std::string samePathKey(std::string_view file)
{
    std::string key(file);
    std::ranges::replace(key, '\\', '/');
    return key;
}

ResourceNames resourceNamesOf(std::string_view text)
{
    ResourceNames names;
    const nlohmann::json root = nlohmann::json::parse(text, nullptr, false);
    if (!root.is_object()) {
        return names;
    }
    readNames(names, root);
    return names;
}

}

bool codeFileName(std::string_view file)
{
    return file.ends_with(".ts") || file.ends_with(".js") || file.ends_with(".mts");
}

std::vector<std::string> usageFilesIn(const std::filesystem::path& folder)
{
    std::vector<std::string> files;
    filesInto(files, folder, {}, 0);
    return files;
}

const std::vector<std::string>& ResourceNames::of(std::string_view kind) const
{
    static const std::vector<std::string> kNone;
    if (kind == kResourceTemplate) {
        return templates;
    }
    if (kind == kResourceRegion) {
        return regions;
    }
    if (kind == kResourcePoint) {
        return points;
    }
    if (kind == kResourcePath) {
        return paths;
    }
    if (kind == kResourceColor) {
        return colors;
    }
    return kNone;
}

bool ResourceNames::has(std::string_view kind, std::string_view name) const
{
    const std::vector<std::string>& list = of(kind);
    return std::ranges::find(list, name) != list.end();
}

std::string ResourceNames::kindOf(std::string_view name) const
{
    for (const std::string_view kind :
         {kResourceTemplate, kResourceRegion, kResourcePoint, kResourcePath, kResourceColor}) {
        if (has(kind, name)) {
            return std::string(kind);
        }
    }
    return {};
}

ResourceNames readResourceNames(const std::filesystem::path& folder)
{
    std::string text;
    if (!readFile(folder / "res" / "resources.json", text)) {
        return {};
    }
    return resourceNamesOf(text);
}

std::vector<CodeExport> codeExportsOf(std::string_view typescript)
{
    std::vector<CodeExport> found;
    const std::vector<tsstrip::CodeToken> tokens = tsstrip::tokenize(typescript);
    int depth = 0;
    std::size_t index = 0;
    while (index < tokens.size()) {
        const tsstrip::CodeToken& token = tokens[index];
        if (depth == 0 && token.kind == tsstrip::TokenKind::Name && token.text == "export"
            && index + 2 < tokens.size()) {
            std::size_t at = index + 1;
            if (tokens[at].kind == tsstrip::TokenKind::Name && tokens[at].text == "async") {
                ++at;
            }
            if (at + 1 < tokens.size() && tokens[at].kind == tsstrip::TokenKind::Name
                && tokens[at].text == "function" && tokens[at + 1].kind == tsstrip::TokenKind::Name) {
                found.push_back({.name = std::string(tokens[at + 1].text),
                                 .line = static_cast<int>(tokens[at].line), .dispatcher = false});
                index = at + 2;
                continue;
            }
            if (at + 3 < tokens.size() && tokens[at].text == "const" && tokens[at + 2].text == "="
                && tokens[at + 3].text == "createDispatcher") {
                found.push_back({.name = std::string(tokens[at + 1].text),
                                 .line = static_cast<int>(tokens[at].line), .dispatcher = true});
                index = at + 4;
                continue;
            }
        }
        if (token.text == "{" || token.text == "(" || token.text == "[") {
            ++depth;
        } else if (token.text == "}" || token.text == ")" || token.text == "]") {
            depth = std::max(0, depth - 1);
        }
        ++index;
    }
    return found;
}

std::uint64_t usageHashOf(std::string_view contents) noexcept
{
    constexpr std::uint64_t kOffset = 14695981039346656037ULL;
    constexpr std::uint64_t kPrime = 1099511628211ULL;
    std::uint64_t hash = kOffset;
    for (const char c : contents) {
        hash ^= static_cast<unsigned char>(c);
        hash *= kPrime;
    }
    return hash;
}

std::string codeUseKey(std::string_view file, std::string_view name)
{
    return "code:" + std::string(file) + ":" + std::string(name);
}

std::string dispatcherUseKey(std::string_view file, std::string_view name)
{
    return "dispatcher:" + std::string(file) + ":" + std::string(name);
}

std::string structUseKey(std::string_view file, std::string_view id)
{
    return id.starts_with("code:") ? "struct:" + std::string(id)
                                   : "struct:" + std::string(file) + ":" + std::string(id);
}

std::string enumUseKey(std::string_view file, std::string_view id)
{
    return id.starts_with("code:") ? "enum:" + std::string(id) : "enum:" + std::string(file) + ":" + std::string(id);
}

std::string resourceUseKey(std::string_view kind, std::string_view name)
{
    return "res:" + std::string(kind) + ":" + std::string(name);
}

std::string componentUseKey(std::string_view ref)
{
    return "component:" + std::string(ref);
}

UsageIndex::UsageIndex(std::shared_ptr<const Api> api, const Labels* labels)
    : m_api(std::move(api)), m_labels(labels)
{
}

void UsageIndex::clear()
{
    m_files.clear();
    m_resources = ResourceNames{};
    m_resourcesHash = 0;
    m_context.reset();
    m_folder.clear();
}

std::shared_ptr<const UsageIndex> UsageIndex::snapshot() const
{
    return std::make_shared<const UsageIndex>(*this);
}

std::string UsageIndex::label(std::string_view key, std::string_view english) const
{
    if (m_labels != nullptr) {
        std::string made = m_labels->text(key);
        if (!made.empty()) {
            return made;
        }
    }
    return std::string(english);
}

bool UsageIndex::known(std::string_view file) const
{
    return m_files.contains(samePathKey(file));
}

std::vector<std::string> UsageIndex::files() const
{
    std::vector<std::string> list;
    list.reserve(m_files.size());
    for (const auto& entry : m_files) {
        list.push_back(entry.first);
    }
    return list;
}

std::vector<CodeExport> UsageIndex::exportsOf(std::string_view file) const
{
    const auto found = m_files.find(samePathKey(file));
    return found == m_files.end() ? std::vector<CodeExport>{} : found->second.uses.exports;
}

UsageAnswer UsageIndex::usesOf(std::string_view key) const
{
    UsageAnswer answer;
    for (const auto& entry : m_files) {
        const auto at = entry.second.uses.at.find(std::string(key));
        if (at == entry.second.uses.at.end()) {
            continue;
        }
        ++answer.files;
        for (const std::size_t index : at->second) {
            answer.places.push_back(entry.second.uses.places[index]);
        }
    }
    return answer;
}

UsageAnswer UsageIndex::usesOfAny(const std::vector<std::string>& keys) const
{
    UsageAnswer answer;
    for (const auto& entry : m_files) {
        bool used = false;
        for (const std::string& key : keys) {
            const auto at = entry.second.uses.at.find(key);
            if (at == entry.second.uses.at.end()) {
                continue;
            }
            used = true;
            for (const std::size_t index : at->second) {
                answer.places.push_back(entry.second.uses.places[index]);
            }
        }
        if (used) {
            ++answer.files;
        }
    }
    return answer;
}

UsageScan UsageIndex::scan(const std::filesystem::path& folder, const OpenTexts& open)
{
    UsageScan result;
    std::string resourcesText;
    const bool haveResources = readFile(folder / "res" / "resources.json", resourcesText);
    const std::uint64_t resourcesHash = haveResources ? usageHashOf(resourcesText) : 0;
    const bool rebuildAll = m_folder != folder || m_context == nullptr || resourcesHash != m_resourcesHash;
    if (rebuildAll) {
        m_folder = folder;
        m_resourcesHash = resourcesHash;
        m_resources = haveResources ? resourceNamesOf(resourcesText) : ResourceNames{};
        m_context = readContext(folder, {}, m_api, m_labels);
        m_files.clear();
        result.opened = m_context != nullptr;
    }
    if (m_context == nullptr) {
        return result;
    }
    std::map<std::string, std::string, std::less<>> texts;
    for (const std::string& file : usageFilesIn(folder)) {
        std::string contents;
        if (!readFile(folder / pathOf(file), contents)) {
            ++result.unread;
            continue;
        }
        texts.insert_or_assign(file, std::move(contents));
    }
    for (const auto& entry : open) {
        const std::string file = samePathKey(entry.first);
        if (file.ends_with(kExtension) || codeFileName(file)) {
            texts.insert_or_assign(file, std::string(entry.second));
        }
    }
    for (auto it = m_files.begin(); it != m_files.end();) {
        if (!texts.contains(it->first)) {
            it = m_files.erase(it);
            ++result.removed;
            continue;
        }
        ++it;
    }
    for (const auto& [file, contents] : texts) {
        const std::uint64_t hash = usageHashOf(contents);
        const auto knownFile = m_files.find(file);
        if (knownFile != m_files.end() && knownFile->second.hash == hash) {
            continue;
        }
        UsageFile uses = compose(file, contents);
        m_files.insert_or_assign(file, Entry{.hash = hash, .uses = std::move(uses)});
        ++result.rebuilt;
    }
    result.files = static_cast<int>(m_files.size());
    return result;
}

UsageFile UsageIndex::compose(std::string_view file, std::string_view contents) const
{
    UsageFile uses;
    if (file.ends_with(kExtension)) {
        if (m_context == nullptr) {
            return uses;
        }
        ReadResult read = readAsset(contents);
        if (!read.asset) {
            return uses;
        }
        composeBlueprint(file, *read.asset, *m_context, uses);
        return uses;
    }
    if (codeFileName(file)) {
        composeCode(contents, uses);
    }
    return uses;
}

void UsageIndex::composeCode(std::string_view contents, UsageFile& uses)
{
    uses.exports = codeExportsOf(contents);
}

void UsageIndex::addPlace(UsageFile& uses, std::string key, UsagePlace place) const
{
    if (key.empty()) {
        return;
    }
    std::vector<std::size_t>& rows = uses.at[key];
    const auto same = [&place](const UsagePlace& each) {
        return each.file == place.file && each.page == place.page && each.node == place.node &&
               each.title == place.title && each.detail == place.detail;
    };
    for (const std::size_t row : rows) {
        if (same(uses.places[row])) {
            return;
        }
    }
    for (std::size_t index = 0; index < uses.places.size(); ++index) {
        if (!same(uses.places[index])) {
            continue;
        }
        rows.push_back(index);
        return;
    }
    rows.push_back(uses.places.size());
    uses.places.push_back(std::move(place));
}

void UsageIndex::addPlaceForTypes(UsageFile& uses, std::string_view file, const Asset& asset, std::string_view type,
                                  UsagePlace place) const
{
    if (type.empty() || m_context == nullptr) {
        return;
    }
    const std::optional<Type> parsed = parseType(type);
    if (!parsed || parsed->container != Container::None) {
        return;
    }
    if (parsed->base == Base::Struct) {
        const StructDef* shape = findStruct(*m_context, asset, parsed->name);
        addPlace(uses, structUseKey(file, shape != nullptr ? shape->id : parsed->name), std::move(place));
    } else if (parsed->base == Base::Enum) {
        const EnumDef* choices = findEnum(*m_context, asset, parsed->name);
        addPlace(uses, enumUseKey(file, choices != nullptr ? choices->id : parsed->name), std::move(place));
    }
}

void UsageIndex::composeBlueprint(std::string_view file, const Asset& asset, const Context& context,
                                  UsageFile& uses) const
{
    composeTypes(file, asset, nullptr, uses);
    for (const Graph& graph : asset.graphs) {
        composeGraph(file, asset, context, graph, uses);
    }
    if (asset.kind == AssetKind::Component && !asset.component.base.empty()) {
        constexpr std::string_view kComponentRef = "component:";
        if (std::string_view(asset.component.base).starts_with(kComponentRef)) {
            const std::string base = asset.component.base.substr(kComponentRef.size());
            if (!base.empty()) {
                addPlace(uses, componentUseKey(base),
                         UsagePlace{.file = std::string(file),
                                    .title = asset.component.name,
                                    .detail = label("ref:componentBase", "Base component")});
            }
        }
    }
}

void UsageIndex::composeTypes(std::string_view file, const Asset& asset, const Graph* graph, UsageFile& uses) const
{
    const std::string main = mainPageOf(asset);
    const std::string mainTitle = pageTitleOf(asset, *m_context, main);
    const std::string fileName(file);
    const auto place = [&](std::string page, std::string pageTitle, std::string title, std::string detail) {
        return UsagePlace{.file = fileName,
                          .page = std::move(page),
                          .pageTitle = std::move(pageTitle),
                          .title = std::move(title),
                          .detail = std::move(detail)};
    };
    if (graph == nullptr) {
        for (const Variable& variable : asset.variables) {
            addPlaceForTypes(uses, file, asset, variable.type,
                             place(main, mainTitle, variable.name, label("ref:variable", "Variable")));
        }
        for (const StructDef& shape : asset.structs) {
            for (const Param& field : shape.fields) {
                addPlaceForTypes(uses, file, asset, field.type,
                                 place(main, mainTitle, shape.name + "." + field.name, label("ref:field", "Field")));
            }
        }
        for (const Dispatcher& dispatcher : asset.dispatchers) {
            for (const Param& param : dispatcher.params) {
                addPlaceForTypes(uses, file, asset, param.type,
                                 place(main, mainTitle, dispatcher.name + "." + param.name,
                                       label("ref:parameter", "Parameter")));
            }
        }
        return;
    }
    const std::string title = pageTitleOf(asset, *m_context, graph->id);
    for (const Variable& variable : graph->locals) {
        addPlaceForTypes(uses, file, asset, variable.type,
                         place(graph->id, title, variable.name, label("ref:variable", "Variable")));
    }
    for (const Param& param : graph->inputs) {
        addPlaceForTypes(uses, file, asset, param.type,
                         place(graph->id, title, param.name, label("ref:parameter", "Parameter")));
    }
    for (const Param& param : graph->outputs) {
        addPlaceForTypes(uses, file, asset, param.type,
                         place(graph->id, title, param.name, label("ref:parameter", "Parameter")));
    }
}

void UsageIndex::composeGraph(std::string_view file, const Asset& asset, const Context& context, const Graph& graph,
                              UsageFile& uses) const
{
    composeTypes(file, asset, &graph, uses);
    const std::string pageTitle = pageTitleOf(asset, context, graph.id);
    for (const Node& node : graph.nodes) {
        if (isGhost(node)) {
            continue;
        }
        composeNode(file, asset, context, graph, node, pageTitle, uses);
    }
}

void UsageIndex::composeNode(std::string_view file, const Asset& asset, const Context& context, const Graph& graph,
                             const Node& node, std::string_view pageTitle, UsageFile& uses) const
{
    const NodeSpec spec = specOf(asset, graph, node, context);
    const auto place = [&](std::string detail) {
        return UsagePlace{.file = std::string(file),
                          .page = graph.id,
                          .pageTitle = std::string(pageTitle),
                          .node = node.id,
                          .title = spec.title,
                          .detail = std::move(detail)};
    };
    for (const std::string& target : referenceTargets(asset, node, context)) {
        std::string key;
        if (target.starts_with("struct:")) {
            key = structUseKey(file, std::string_view(target).substr(7));
        } else if (target.starts_with("enum:")) {
            key = enumUseKey(file, std::string_view(target).substr(5));
        } else {
            continue;
        }
        addPlace(uses, key, place(referenceDetail(asset, graph, node, target, context)));
    }
    const auto pinTypes = [&](const std::vector<PinSpec>& pins) {
        for (const PinSpec& pin : pins) {
            if (pin.exec || pin.type.empty()) {
                continue;
            }
            addPlaceForTypes(uses, file, asset, pin.type, place(label("ref:pin", "Pin")));
        }
    };
    pinTypes(spec.inputs);
    pinTypes(spec.outputs);
    if (node.type == "convert") {
        addPlaceForTypes(uses, file, asset, dataText(node.data, "from"), place(label("ref:pin", "Pin")));
        addPlaceForTypes(uses, file, asset, dataText(node.data, "to"), place(label("ref:pin", "Pin")));
    }
    const auto resourceUse = [&](std::string_view kind, std::string_view name) {
        if (kind.empty() || name.empty() || !m_resources.has(kind, name)) {
            return;
        }
        addPlace(uses, resourceUseKey(kind, name), place(label("ref:resource" + std::string(kind), "Resource")));
    };
    for (const PinSpec& pin : spec.inputs) {
        const std::string kind = pinResourceKind(pin.type);
        if (!kind.empty()) {
            resourceUse(kind, valueText(node, pin.id));
        }
    }
    if ((node.type == "call.api" || node.type == "get.api" || node.type == "set.api" || node.type == "event.api")
        && context.api != nullptr) {
        const ApiMember* member = context.api->find(dataText(node.data, "member"));
        if (member != nullptr) {
            for (const TypeParam& param : chosenParams(*member, node)) {
                const std::string kind = apiResourceKind(param.type);
                if (!kind.empty()) {
                    resourceUse(kind, valueText(node, param.name));
                }
            }
        }
    }
    if (node.type == "call.library" || node.type == "call.blueprint") {
        const std::string target = dataText(node.data, "file");
        const std::string name = dataText(node.data, "name");
        if (codeFileName(target) && !name.empty()) {
            addPlace(uses, codeUseKey(target, name), place(label("ref:call", "Call")));
        }
    }
    if (node.type == "event.codeDispatcher" || node.type == "call.codeDispatcher" || node.type == "bind.codeDispatcher"
        || node.type == "unbind.codeDispatcher") {
        const std::string target = dataText(node.data, "file");
        const std::string name = dataText(node.data, "name");
        if (codeFileName(target) && !name.empty()) {
            addPlace(uses, dispatcherUseKey(target, name), place(label("ref:call", "Call")));
        }
    }
    if (node.type == "delegate.create") {
        const std::string target = dataText(node.data, "target");
        constexpr std::string_view kLibrary = "library:";
        if (target.starts_with(kLibrary)) {
            const std::string rest = target.substr(kLibrary.size());
            const std::size_t colon = rest.rfind(':');
            if (colon != std::string::npos && colon > 0 && colon + 1 < rest.size()
                && codeFileName(rest.substr(0, colon))) {
                addPlace(uses, codeUseKey(rest.substr(0, colon), rest.substr(colon + 1)),
                         place(label("ref:create", "Create event")));
            }
        }
    }
}

}