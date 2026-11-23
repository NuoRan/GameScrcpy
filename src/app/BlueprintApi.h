#pragma once

#include <gs/bp/Api.h>
#include <gs/bp/Context.h>
#include <gs/script/LogicHost.h>

#include <nlohmann/json.hpp>

#include <QString>

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace gs::app {

[[nodiscard]] nlohmann::json installedApiSpaces();
[[nodiscard]] std::shared_ptr<const bp::Api> blueprintApiFor(const nlohmann::json& spaces);
[[nodiscard]] std::shared_ptr<const bp::Api> blueprintApi();
[[nodiscard]] const bp::Labels* blueprintLabels();
[[nodiscard]] QString blueprintApiProblem();

struct BlueprintProblem {
    std::string module;
    std::string node;
    std::string code;
    std::string text;
    bool error = true;
};

[[nodiscard]] std::shared_ptr<const script::ScriptFiles>
compileBlueprints(const std::filesystem::path& folder, const std::vector<script::ComponentModule>& components,
                  bool debug, std::vector<BlueprintProblem>& problems);

[[nodiscard]] std::string entryModule(const std::filesystem::path& folder, std::string_view codeEntry,
                                      std::string_view blueprintName);

void keepCompiledModules(script::ScriptSource& source);

}
