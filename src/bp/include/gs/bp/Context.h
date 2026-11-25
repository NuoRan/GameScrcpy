#pragma once

#include "gs/bp/Asset.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::bp {

class Api;

class Labels
{
public:
    Labels() = default;
    Labels(const Labels&) = default;
    Labels& operator=(const Labels&) = default;
    virtual ~Labels() = default;

    [[nodiscard]] virtual std::string text(std::string_view key) const = 0;
    [[nodiscard]] virtual std::string english(std::string_view key) const = 0;
    [[nodiscard]] virtual std::string keyName(std::string_view key) const = 0;
    [[nodiscard]] virtual std::string earlierNames(std::string_view) const { return {}; }
    [[nodiscard]] virtual std::string rule(std::string_view) const { return {}; }
};

struct ControlSetting {
    std::string name;
    std::string kind;
    std::string label;
};

struct ControlInfo {
    std::string id;
    std::string name;
    std::string type;
    std::string key;
    std::string component;
    std::vector<ControlSetting> settings;
};

struct ProfileVariable {
    std::string id;
    std::string name;
    std::string kind;
};

struct BlueprintVariable {
    std::string file;
    std::string id;
    std::string name;
    std::string type;
};

struct KeyFile {
    std::string file;
    std::string control;
};

inline constexpr char kBlueprintVariableSeparator = '|';

[[nodiscard]] std::string blueprintVariableRef(std::string_view file, std::string_view id);
[[nodiscard]] std::optional<std::pair<std::string, std::string>> blueprintVariableOf(std::string_view ref);

struct ImageInfo {
    std::string name;
    std::string preview;
};

struct ExtensionInfo {
    std::string owner;
    std::string name;
};

struct Signature {
    std::vector<Param> inputs;
    std::vector<Param> outputs;
    bool latent = false;
    bool pure = false;
    std::string description;
    std::string category;
    std::string displayName;
    std::vector<std::string> keywords;
    bool deprecated = false;
    std::string deprecatedNote;
    bool pureIgnored = false;
};

struct InterfaceFunction {
    std::string name;
    std::vector<Param> inputs;
    std::vector<Param> outputs;
    std::string description;
    std::string category;
};

struct InterfaceInfo {
    std::string name;
    std::string file;
    std::vector<InterfaceFunction> functions;
    std::vector<std::string> implementers;
};

enum class ExternalKind : std::uint8_t { Function, Event, Dispatcher };

struct External {
    std::string file;
    std::string name;
    ExternalKind kind = ExternalKind::Function;
    Signature signature;
};

inline constexpr std::string_view kCodeLibrary = "library.ts";
inline constexpr std::string_view kBlueprintLibrary = "library.gsbp";

struct Macro {
    std::string file;
    Graph graph;
};

struct CodeMethod {
    std::string name;
    std::vector<Param> params;
    std::string returnType;
    std::string description;
    bool latent = false;
    bool hasDefault = false;
};

struct OverrideChoice {
    std::string name;
    std::string title;
    bool code = false;
    bool returns = false;
    bool hasDefault = false;
};

struct Context {
    std::shared_ptr<const Api> api;
    const Labels* labels = nullptr;
    std::vector<ControlInfo> controls;
    std::vector<ControlInfo> gone;
    std::vector<ProfileVariable> vars;
    std::vector<BlueprintVariable> blueprintVars;
    std::vector<KeyFile> keyFiles;
    std::vector<ImageInfo> images;
    std::vector<std::string> regions;
    std::vector<std::string> points;
    std::vector<ExtensionInfo> extensions;
    std::vector<External> external;
    std::vector<Macro> macros;
    std::vector<InterfaceInfo> interfaces;
    std::vector<std::string> files;
    std::string fileName;
    std::string ownControl;
    bool readOnly = false;
    std::string baseShape;
    std::string baseRef;
    std::string baseProblem;
    std::vector<StructDef> codeStructs;
    std::vector<EnumDef> codeEnums;
    std::vector<CodeMethod> codeMethods;
};

[[nodiscard]] const std::string& baseShapeOf(const Context& context) noexcept;
[[nodiscard]] std::vector<CodeMethod> codeOverrideMethods(std::string_view typescript);
[[nodiscard]] const CodeMethod* findCodeMethod(const Context& context, std::string_view name) noexcept;
[[nodiscard]] std::vector<OverrideChoice> overridableMembers(const Context& context);
[[nodiscard]] std::string codeOverrideOf(const Graph& graph);
void readCodeOverride(Context& context, const std::filesystem::path& folder);

[[nodiscard]] std::string ownControlOf(std::string_view module);
[[nodiscard]] const InterfaceInfo* findInterface(const Context& context, std::string_view name) noexcept;
[[nodiscard]] const InterfaceFunction* findInterfaceFunction(const InterfaceInfo& info, std::string_view name) noexcept;
[[nodiscard]] std::shared_ptr<Context> readContext(const std::filesystem::path& folder, std::string_view module,
                                                   std::shared_ptr<const Api> api, const Labels* labels);
[[nodiscard]] std::vector<External> externalsOf(const Asset& asset, std::string_view file);
[[nodiscard]] std::vector<External> codeLibraryFunctions(std::string_view typescript);
[[nodiscard]] std::vector<External> codeDispatchers(std::string_view typescript);

}
