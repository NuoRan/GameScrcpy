#pragma once

#include <gs/script/LogicHost.h>

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace gs::cli {

struct BlueprintProblem {
    std::string module;
    std::string node;
    std::string code;
    std::string text;
    bool error = true;
};

[[nodiscard]] std::shared_ptr<const script::ScriptFiles> compileBlueprints(const std::filesystem::path& folder,
                                                                            bool debug,
                                                                            std::vector<BlueprintProblem>& problems);

}
