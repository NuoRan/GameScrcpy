#include "ScriptBlueprints.h"

#include "ScriptTools.h"

#include <gs/bp/Api.h>
#include <gs/bp/Compile.h>
#include <gs/bp/Context.h>
#include <gs/script/ApiFiles.h>
#include <gs/script/Services.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <iterator>
#include <mutex>
#include <utility>

namespace gs::cli {

namespace {

struct ApiTexts {
    std::string report;
    std::string declarations;
};

const ApiTexts& apiTexts()
{
    static const ApiTexts texts = [] {
        ApiTexts found;
        for (const script::ApiFile& file : script::apiFiles()) {
            if (file.path.ends_with("api-report.json")) {
                found.report = file.contents;
            } else if (file.path.ends_with("gamescrcpy.d.ts")) {
                found.declarations = file.contents;
            }
        }
        return found;
    }();
    return texts;
}

nlohmann::json nodeSpaces(const std::vector<script::NodeInfo>& nodes)
{
    nlohmann::json spaces = nlohmann::json::array();
    for (const script::NodeInfo& node : nodes) {
        const std::string path = script::nodePath(node.extension, node.name);
        const std::string owner = path.substr(0, path.rfind('.'));
        auto space = std::find_if(spaces.begin(), spaces.end(),
                                  [&owner](const nlohmann::json& each) { return each.at("name") == owner; });
        if (space == spaces.end()) {
            spaces.push_back({{"name", owner}, {"functions", nlohmann::json::array()}});
            space = std::prev(spaces.end());
        }
        (*space)["functions"].push_back({{"name", node.name}, {"signature", script::nodeSignature(node)}});
    }
    return spaces;
}

class KeyLabels final : public bp::Labels
{
public:
    [[nodiscard]] std::string text(std::string_view key) const override { return std::string(key); }
    [[nodiscard]] std::string english(std::string_view key) const override { return std::string(key); }
    [[nodiscard]] std::string keyName(std::string_view key) const override { return std::string(key); }
};

}

std::shared_ptr<const script::ScriptFiles> compileBlueprints(const std::filesystem::path& folder, bool debug,
                                                             std::vector<BlueprintProblem>& problems)
{
    BlueprintBuild build = buildBlueprints(folder, debug);
    problems.insert(problems.end(), std::make_move_iterator(build.problems.begin()),
                    std::make_move_iterator(build.problems.end()));
    return build.compiled;
}

std::string blueprintDeclarationsFile(std::string_view module)
{
    constexpr std::string_view suffix = ".gsbp";
    std::string name(module);
    if (name.ends_with(suffix)) {
        name.resize(name.size() - suffix.size());
        name += ".d.gsbp.ts";
    } else {
        name += ".d.ts";
    }
    return name;
}

BlueprintBuild buildBlueprints(const std::filesystem::path& folder, bool debug)
{
    BlueprintBuild out;
    std::string listing;
    const std::vector<std::string> modules = folder.empty() ? std::vector<std::string>()
                                                           : bp::blueprintModules(folder, &listing);
    if (!listing.empty()) {
        out.problems.push_back({.module = std::string(),
                                .node = std::string(),
                                .code = std::string(),
                                .text = listing,
                                .error = true});
    }
    if (modules.empty()) {
        return out;
    }
    static std::mutex mutex;
    static bool loaded = false;
    static std::string cachedNodes;
    static bp::ApiLoad cached;
    const nlohmann::json spaces = nodeSpaces(installedNodes());
    const std::string key = spaces.dump();
    bp::ApiLoad apiLoad;
    {
        const std::scoped_lock lock(mutex);
        if (!loaded || key != cachedNodes) {
            std::string report = apiTexts().report;
            if (!spaces.empty()) {
                nlohmann::json root = nlohmann::json::parse(report, nullptr, false);
                if (root.is_object() && root["namespaces"].is_array()) {
                    for (const nlohmann::json& space : spaces) {
                        root["namespaces"].push_back(space);
                    }
                    report = root.dump();
                }
            }
            cached = bp::loadApi(report, apiTexts().declarations);
            cachedNodes = key;
            loaded = true;
        }
        apiLoad = cached;
    }
    if (!apiLoad.error.empty()) {
        out.problems.push_back({.module = std::string(),
                                .node = std::string(),
                                .code = "GS-CHECK-009",
                                .text = "cannot read the API description: " + apiLoad.error,
                                .error = true});
    }
    const std::shared_ptr<const bp::Api> api = apiLoad.api;
    static const KeyLabels labels;
    const bp::ContextFor contextFor = [folder, api](const std::string& module) {
        return bp::readContext(folder, module, api, &labels);
    };
    const bp::FolderResult result = bp::compileFolder(folder, contextFor, debug);
    auto compiled = std::make_shared<script::ScriptFiles>();
    for (const auto& [module, text] : result.modules) {
        const auto found = result.results.find(module);
        if (found != result.results.end() && !found->second.ok) {
            continue;
        }
        compiled->insert_or_assign(module, text);
    }
    for (const auto& [module, why] : result.unreadable) {
        out.problems.push_back({.module = module, .code = "GS-CHECK-004", .text = why, .error = true});
    }
    for (const auto& [module, run] : result.results) {
        if (!run.declarations.empty()) {
            out.declarations.insert_or_assign(module, run.declarations);
        }
        for (const bp::Diagnostic& diagnostic : run.diagnostics) {
            out.problems.push_back({.module = module,
                                    .graph = diagnostic.graph,
                                    .node = diagnostic.node,
                                    .pin = diagnostic.pin,
                                    .code = diagnostic.code,
                                    .text = diagnostic.text,
                                    .error = diagnostic.severity == bp::Severity::Error});
        }
    }
    if (!compiled->empty()) {
        out.compiled = std::move(compiled);
    }
    return out;
}

}
