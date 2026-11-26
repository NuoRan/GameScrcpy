#pragma once

#include "gs/bp/Asset.h"
#include "gs/bp/Context.h"
#include "gs/bp/References.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace gs::bp {

struct UsagePlace {
    std::string file;
    std::string page;
    std::string pageTitle;
    std::string node;
    std::string title;
    std::string detail;
};

struct UsageAnswer {
    std::vector<UsagePlace> places;
    int files = 0;
};

struct ResourceNames {
    std::vector<std::string> templates;
    std::vector<std::string> regions;
    std::vector<std::string> points;
    std::vector<std::string> paths;
    std::vector<std::string> colors;

    [[nodiscard]] const std::vector<std::string>& of(std::string_view kind) const;
    [[nodiscard]] bool has(std::string_view kind, std::string_view name) const;
    [[nodiscard]] std::string kindOf(std::string_view name) const;

    friend bool operator==(const ResourceNames&, const ResourceNames&) = default;
};

struct CodeExport {
    std::string name;
    int line = 0;
    bool dispatcher = false;
};

struct UsageFile {
    std::vector<UsagePlace> places;
    std::map<std::string, std::vector<std::size_t>, std::less<>> at;
    std::vector<CodeExport> exports;
};

struct UsageScan {
    int files = 0;
    int rebuilt = 0;
    int removed = 0;
    int unread = 0;
    bool opened = false;
};

inline constexpr std::string_view kResourceTemplate = "template";
inline constexpr std::string_view kResourceRegion = "region";
inline constexpr std::string_view kResourcePoint = "point";
inline constexpr std::string_view kResourcePath = "path";
inline constexpr std::string_view kResourceColor = "color";

[[nodiscard]] bool codeFileName(std::string_view file);
[[nodiscard]] std::vector<std::string> usageFilesIn(const std::filesystem::path& folder);
[[nodiscard]] ResourceNames readResourceNames(const std::filesystem::path& folder);
[[nodiscard]] std::vector<CodeExport> codeExportsOf(std::string_view typescript);
[[nodiscard]] std::uint64_t usageHashOf(std::string_view contents) noexcept;

[[nodiscard]] std::string codeUseKey(std::string_view file, std::string_view name);
[[nodiscard]] std::string dispatcherUseKey(std::string_view file, std::string_view name);
[[nodiscard]] std::string structUseKey(std::string_view file, std::string_view id);
[[nodiscard]] std::string enumUseKey(std::string_view file, std::string_view id);
[[nodiscard]] std::string resourceUseKey(std::string_view kind, std::string_view name);
[[nodiscard]] std::string componentUseKey(std::string_view ref);

class UsageIndex
{
public:
    UsageIndex(std::shared_ptr<const Api> api, const Labels* labels);

    [[nodiscard]] UsageScan scan(const std::filesystem::path& folder, const OpenTexts& open);
    [[nodiscard]] std::shared_ptr<const UsageIndex> snapshot() const;
    void clear();

    [[nodiscard]] const std::filesystem::path& folder() const noexcept { return m_folder; }
    [[nodiscard]] const ResourceNames& resources() const noexcept { return m_resources; }
    [[nodiscard]] const Context* context() const noexcept { return m_context.get(); }
    [[nodiscard]] bool known(std::string_view file) const;
    [[nodiscard]] std::size_t size() const noexcept { return m_files.size(); }

    [[nodiscard]] UsageFile compose(std::string_view file, std::string_view contents) const;
    [[nodiscard]] UsageAnswer usesOf(std::string_view key) const;
    [[nodiscard]] UsageAnswer usesOfAny(const std::vector<std::string>& keys) const;
    [[nodiscard]] std::vector<CodeExport> exportsOf(std::string_view file) const;
    [[nodiscard]] std::vector<std::string> files() const;

private:
    struct Entry {
        std::uint64_t hash = 0;
        UsageFile uses;
    };

    void composeBlueprint(std::string_view file, const Asset& asset, const Context& context, UsageFile& uses) const;
    static void composeCode(std::string_view contents, UsageFile& uses);
    void composeGraph(std::string_view file, const Asset& asset, const Context& context, const Graph& graph,
                      UsageFile& uses) const;
    void composeTypes(std::string_view file, const Asset& asset, const Graph* graph, UsageFile& uses) const;
    void composeNode(std::string_view file, const Asset& asset, const Context& context, const Graph& graph,
                     const Node& node, std::string_view pageTitle, UsageFile& uses) const;
    void addPlace(UsageFile& uses, std::string key, UsagePlace place) const;
    void addPlaceForTypes(UsageFile& uses, std::string_view file, const Asset& asset, std::string_view type,
                          UsagePlace place) const;
    [[nodiscard]] std::string label(std::string_view key, std::string_view english) const;

    std::shared_ptr<const Api> m_api;
    const Labels* m_labels = nullptr;
    std::shared_ptr<Context> m_context;
    std::filesystem::path m_folder;
    std::uint64_t m_resourcesHash = 0;
    ResourceNames m_resources;
    std::map<std::string, Entry, std::less<>> m_files;
};

}