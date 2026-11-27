#include "BlueprintApi.h"

#include "BlueprintLabels.h"
#include "ComponentLibrary.h"
#include "NativeExtensions.h"
#include "QtConversions.h"

#include <gs/bp/Compile.h>
#include <gs/script/ApiFiles.h>
#include <gs/script/Services.h>

#include <nlohmann/json.hpp>

#include <QCoreApplication>
#include <QString>

#include <algorithm>
#include <iterator>
#include <mutex>
#include <utility>

namespace gs::app {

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

std::vector<script::NodeInfo> installedNodes()
{
    const NativeExtensions* native = NativeExtensions::instance();
    return native != nullptr ? native->nodes() : std::vector<script::NodeInfo>{};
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

class AppLabels final : public bp::Labels
{
public:
    [[nodiscard]] std::string text(std::string_view key) const override { return labels().text(key); }
    [[nodiscard]] std::string english(std::string_view key) const override { return labels().english(key); }
    [[nodiscard]] std::string keyName(std::string_view key) const override { return labels().keyName(key); }
    [[nodiscard]] std::string earlierNames(std::string_view name) const override
    {
        return labels().earlierNames(name);
    }
    [[nodiscard]] std::string rule(std::string_view code) const override { return labels().rule(code); }

private:
    [[nodiscard]] static const BlueprintLabels& labels()
    {
        static const BlueprintLabels all;
        return all;
    }
};

void compileFolderInto(const std::filesystem::path& folder, const std::string& prefix, bool debug,
                       script::ScriptFiles& into, std::vector<BlueprintProblem>& problems,
                       const std::shared_ptr<const bp::Api>& api, const bp::Labels* labels)
{
    std::string listing;
    const std::vector<std::string> modules = folder.empty() ? std::vector<std::string>()
                                                           : bp::blueprintModules(folder, &listing);
    if (!listing.empty()) {
        problems.push_back({.module = prefix, .text = listing, .error = true});
    }
    if (modules.empty()) {
        return;
    }
    const bp::ContextFor contextFor = [folder, api, labels](const std::string& module) {
        std::shared_ptr<bp::Context> context = bp::readContext(folder, module, api, labels);
        if (ComponentLibrary* library = ComponentLibrary::instance()) {
            library->refineComponentContext(*context);
        }
        return context;
    };
    const bp::FolderResult result = bp::compileFolder(folder, contextFor, debug);
    for (const auto& [module, text] : result.modules) {
        const auto compiled = result.results.find(module);
        if (compiled != result.results.end() && !compiled->second.ok) {
            continue;
        }
        into.insert_or_assign(prefix + module, text);
    }
    for (const auto& [module, why] : result.unreadable) {
        problems.push_back({.module = prefix + module, .text = why, .error = true});
    }
    for (const auto& [module, run] : result.results) {
        for (const bp::Diagnostic& diagnostic : run.diagnostics) {
            if (diagnostic.severity != bp::Severity::Error) {
                continue;
            }
            problems.push_back({.module = prefix + module,
                                .node = diagnostic.node,
                                .code = diagnostic.code,
                                .text = diagnostic.text,
                                .error = true});
        }
    }
}

}

namespace {

struct ApiCache {
    std::mutex mutex;
    bool loaded = false;
    std::string nodes;
    bp::ApiLoad load;
};

ApiCache& apiCache()
{
    static ApiCache cache;
    return cache;
}

bp::ApiLoad blueprintApiLoadFor(const nlohmann::json& spaces)
{
    ApiCache& cache = apiCache();
    const std::string key = spaces.dump();
    const std::scoped_lock lock(cache.mutex);
    if (!cache.loaded || key != cache.nodes) {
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
        cache.load = bp::loadApi(report, apiTexts().declarations);
        cache.nodes = key;
        cache.loaded = true;
    }
    return cache.load;
}

}

nlohmann::json installedApiSpaces()
{
    return nodeSpaces(installedNodes());
}

std::shared_ptr<const bp::Api> blueprintApiFor(const nlohmann::json& spaces)
{
    return blueprintApiLoadFor(spaces).api;
}

std::shared_ptr<const bp::Api> blueprintApi()
{
    return blueprintApiFor(installedApiSpaces());
}

QString blueprintApiProblem()
{
    ApiCache& cache = apiCache();
    std::string error;
    {
        const std::scoped_lock lock(cache.mutex);
        error = cache.load.error;
    }
    if (error.empty()) {
        return {};
    }
    return QCoreApplication::translate("BlueprintApi", "The script API description cannot be read: %1")
        .arg(toQString(error));
}

const bp::Labels* blueprintLabels()
{
    static const AppLabels all;
    return &all;
}

std::shared_ptr<const script::ScriptFiles> compileBlueprints(const std::filesystem::path& folder,
                                                             const std::vector<script::ComponentModule>& components,
                                                             bool debug, std::vector<BlueprintProblem>& problems)
{
    auto compiled = std::make_shared<script::ScriptFiles>();
    const std::shared_ptr<const bp::Api> api = blueprintApi();
    const bp::Labels* labels = blueprintLabels();
    compileFolderInto(folder, {}, debug, *compiled, problems, api, labels);
    for (const script::ComponentModule& component : components) {
        if (component.ref.empty() || component.folder.empty()) {
            continue;
        }
        compileFolderInto(component.folder, "@component/" + component.ref + "/", debug, *compiled, problems, api,
                          labels);
    }
    return compiled->empty() ? nullptr : compiled;
}

std::string entryModule(const std::filesystem::path& folder, std::string_view codeEntry,
                        std::string_view blueprintName)
{
    const std::string blueprint(blueprintName);
    std::error_code error;
    if (!folder.empty() && std::filesystem::is_regular_file(folder / blueprint, error)) {
        return blueprint;
    }
    return std::string(codeEntry);
}

void keepCompiledModules(script::ScriptSource& source)
{
    if (source.compiled == nullptr) {
        return;
    }
    const script::ScriptFiles& compiled = *source.compiled;
    std::erase_if(source.modules, [&compiled](const std::string& module) {
        return module.ends_with(".gsbp") && compiled.find(module) == compiled.end();
    });
    std::erase_if(source.components, [&compiled](const script::ComponentModule& component) {
        if (!component.entry.ends_with(".gsbp")) {
            return false;
        }
        return compiled.find("@component/" + component.ref + "/" + component.entry) == compiled.end();
    });
}

}
