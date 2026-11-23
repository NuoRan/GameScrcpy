#include "BlueprintImports.h"

#include "QtConversions.h"
#include "ScriptWorkbenchFiles.h"

#include <gs/bp/Asset.h>
#include <gs/bp/Compile.h>
#include <gs/bp/Context.h>

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include <algorithm>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::app {

namespace {

struct CachedMembers {
    QString key;
    std::vector<BlueprintMember> members;
};

constexpr std::size_t kMostCachedModules = 16;

std::mutex& cacheMutex()
{
    static std::mutex made;
    return made;
}

std::vector<CachedMembers>& cacheEntries()
{
    static std::vector<CachedMembers> made;
    return made;
}

QString moduleOf(const QString& document, QStringView specifier)
{
    const qsizetype slash = document.lastIndexOf(u'/');
    const QString base = slash < 0 ? QString() : document.left(slash + 1);
    const QString joined = QDir::cleanPath(base + specifier.toString());
    if (joined.isEmpty() || joined == QStringLiteral("..") || joined.startsWith(QStringLiteral("../"))) {
        return {};
    }
    return joined;
}

std::optional<QString> documentationOf(const gs::bp::Asset& asset, const QString& name)
{
    const std::string wanted = name.toStdString();
    for (const gs::bp::Graph& graph : asset.graphs) {
        if (graph.kind == gs::bp::GraphKind::Function && graph.isPublic && graph.name == wanted
            && !graph.description.empty()) {
            return toQString(graph.description);
        }
    }
    return std::nullopt;
}

std::vector<BlueprintMember> membersFrom(const std::string& declarations, const gs::bp::Asset& asset)
{
    constexpr std::string_view kFunction = "export declare function ";
    constexpr std::string_view kValue = "export declare const ";
    constexpr std::string_view kDefault = "export default class ";
    std::vector<BlueprintMember> members;
    std::size_t start = 0;
    while (start < declarations.size()) {
        std::size_t end = declarations.find('\n', start);
        if (end == std::string::npos) {
            end = declarations.size();
        }
        const std::string line = declarations.substr(start, end - start);
        start = end + 1;
        if (line.starts_with(kFunction)) {
            const std::size_t open = line.find('(', kFunction.size());
            if (open == std::string::npos) {
                continue;
            }
            BlueprintMember member;
            member.name = toQString(std::string_view(line).substr(kFunction.size(), open - kFunction.size()));
            std::string_view tail(line);
            tail.remove_prefix(open);
            if (tail.ends_with(';')) {
                tail.remove_suffix(1);
            }
            member.kind = QStringLiteral("function");
            member.detail = toQString(tail);
            member.documentation = documentationOf(asset, member.name).value_or(QString());
            members.push_back(std::move(member));
            continue;
        }
        if (line.starts_with(kValue)) {
            const std::size_t colon = line.find(':', kValue.size());
            if (colon == std::string::npos) {
                continue;
            }
            BlueprintMember member;
            member.name = toQString(std::string_view(line).substr(kValue.size(), colon - kValue.size()));
            std::string_view tail(line);
            tail.remove_prefix(colon + 1);
            while (!tail.empty() && tail.front() == ' ') {
                tail.remove_prefix(1);
            }
            if (tail.ends_with(';')) {
                tail.remove_suffix(1);
            }
            member.kind = QStringLiteral("variable");
            member.detail = toQString(tail);
            member.documentation = documentationOf(asset, member.name).value_or(QString());
            members.push_back(std::move(member));
            continue;
        }
        if (line.starts_with(kDefault)) {
            std::string_view text(line);
            text.remove_prefix(7);
            if (text.ends_with(" {")) {
                text.remove_suffix(2);
            }
            BlueprintMember member;
            member.name = QStringLiteral("default");
            member.kind = QStringLiteral("variable");
            member.detail = toQString(text);
            members.push_back(std::move(member));
        }
    }
    return members;
}

}

ImportClause importClauseAt(QStringView line, qsizetype cursor)
{
    static const QRegularExpression pattern(
        QStringLiteral(R"(^\s*import\s*(?:type\s*)?\{([^}]*)\}\s*from\s*["']([^"']+)["'])"));
    const QRegularExpressionMatch found = pattern.match(line.toString());
    if (!found.hasMatch()) {
        return {};
    }
    if (cursor < found.capturedStart(1) || cursor > found.capturedEnd(1)) {
        return {};
    }
    const QString specifier = found.captured(2);
    if (!specifier.startsWith(QStringLiteral("./")) && !specifier.startsWith(QStringLiteral("../"))) {
        return {};
    }
    if (!specifier.endsWith(QStringLiteral(".gsbp"))) {
        return {};
    }
    return {.inside = true, .specifier = specifier};
}

std::vector<BlueprintMember> blueprintMembersOf(const QString& folder, const QString& document,
                                                QStringView specifier)
{
    const QString module = moduleOf(document, specifier);
    if (module.isEmpty()) {
        return {};
    }
    const QFileInfo info(QDir(folder).filePath(module));
    if (!info.isFile()) {
        return {};
    }
    const QString key = info.absoluteFilePath() + QStringLiteral("|") + QString::number(info.size())
                      + QStringLiteral("|") + QString::number(info.lastModified().toMSecsSinceEpoch());
    {
        const std::scoped_lock lock(cacheMutex());
        const auto found = std::find_if(cacheEntries().begin(), cacheEntries().end(),
                                        [&key](const CachedMembers& each) { return each.key == key; });
        if (found != cacheEntries().end()) {
            return found->members;
        }
    }
    QFile file(info.absoluteFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray bytes = file.readAll();
    const std::string text(bytes.data(), static_cast<std::size_t>(bytes.size()));
    const gs::bp::ReadResult read = gs::bp::readAsset(text);
    if (!read.asset) {
        return {};
    }
    const std::shared_ptr<const gs::bp::Context> context = blueprintContext(folder, module);
    if (context == nullptr) {
        return {};
    }
    const gs::bp::CompileResult result = gs::bp::compile(
        *read.asset, *context, gs::bp::CompileOptions{.module = module.toStdString(), .debug = false});
    std::vector<BlueprintMember> members = membersFrom(result.declarations, *read.asset);
    {
        const std::scoped_lock lock(cacheMutex());
        if (cacheEntries().size() >= kMostCachedModules) {
            cacheEntries().erase(cacheEntries().begin());
        }
        cacheEntries().push_back({key, members});
    }
    return members;
}

}
