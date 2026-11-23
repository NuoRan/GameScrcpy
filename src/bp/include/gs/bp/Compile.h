#pragma once

#include "gs/bp/Asset.h"
#include "gs/bp/Context.h"
#include "gs/bp/Rules.h"

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace gs::bp {

struct CompileOptions {
    std::string module;
    bool debug = false;
};

struct CompileResult {
    bool ok = false;
    std::string javascript;
    std::string declarations;
    std::vector<Diagnostic> diagnostics;
};

[[nodiscard]] CompileResult compile(const Asset& asset, const Context& context, const CompileOptions& options);

using ContextFor = std::function<std::shared_ptr<const Context>(const std::string& module)>;

struct FolderResult {
    std::map<std::string, std::string, std::less<>> modules;
    std::map<std::string, CompileResult, std::less<>> results;
    std::map<std::string, std::string, std::less<>> unreadable;
};

[[nodiscard]] std::vector<std::string> blueprintModules(const std::filesystem::path& folder,
                                                       std::string* problem = nullptr);
[[nodiscard]] FolderResult compileFolder(const std::filesystem::path& folder, const ContextFor& contextFor, bool debug);

}
