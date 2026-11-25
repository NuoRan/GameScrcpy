#pragma once

#include <gs/script/LogicHost.h>

#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace gs::cli {

struct BlueprintProblem {
    std::string module;
    std::string graph;
    std::string node;
    std::string pin;
    std::string code;
    std::string text;
    std::vector<std::string> arguments;
    std::string title;
    std::string pageTitle;
    bool error = true;
};

struct BlueprintBuild {
    std::shared_ptr<const script::ScriptFiles> compiled;
    std::map<std::string, std::string, std::less<>> declarations;
    std::vector<BlueprintProblem> problems;
};

[[nodiscard]] BlueprintBuild buildBlueprints(const std::filesystem::path& folder, bool debug);
[[nodiscard]] std::string blueprintDeclarationsFile(std::string_view module);
[[nodiscard]] std::shared_ptr<const script::ScriptFiles> compileBlueprints(const std::filesystem::path& folder,
                                                                            bool debug,
                                                                            std::vector<BlueprintProblem>& problems);

}
