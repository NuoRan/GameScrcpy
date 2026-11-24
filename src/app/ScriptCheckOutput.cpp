#include "ScriptWorkbenchFiles.h"

#include "BlueprintApi.h"
#include "ComponentLibrary.h"

#include <gs/bp/Api.h>
#include <gs/bp/Blueprint.h>
#include <gs/bp/Context.h>

#include <nlohmann/json.hpp>

#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>

#include <algorithm>
#include <array>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::app {

namespace {

std::filesystem::path toPath(const QString& text)
{
    return {text.toStdWString()};
}

QString rowText(const nlohmann::ordered_json& row, std::string_view key)
{
    const auto found = row.find(std::string(key));
    if (found == row.end() || !found->is_string()) {
        return {};
    }
    return QString::fromStdString(found->get<std::string>());
}

struct BlueprintProblems {
    std::map<std::array<QString, 4>, nlohmann::ordered_json> rows;
};

std::optional<BlueprintProblems> readBlueprintProblems(const QString& folder, const QString& file)
{
    QFile document(QDir(folder).absoluteFilePath(file));
    if (!document.open(QIODevice::ReadOnly)) {
        return std::nullopt;
    }
    bp::ReadResult read = bp::readAsset(document.readAll().toStdString());
    if (!read.asset) {
        return std::nullopt;
    }
    std::shared_ptr<bp::Context> context =
        bp::readContext(toPath(folder), file.toStdString(), blueprintApi(), blueprintLabels());
    if (context == nullptr) {
        return std::nullopt;
    }
    if (ComponentLibrary* library = ComponentLibrary::instance()) {
        library->refineComponentContext(*context);
    }
    const bp::Blueprint blueprint(std::make_shared<const bp::Asset>(std::move(*read.asset)), context);
    BlueprintProblems made;
    for (const nlohmann::ordered_json& row : blueprint.results()) {
        made.rows[{rowText(row, "code"), rowText(row, "page"), rowText(row, "node"), rowText(row, "pin")}] = row;
    }
    return made;
}

void resolveBlueprintProblems(const QString& folder, std::vector<ScriptProblem>& problems)
{
    std::map<QString, std::optional<BlueprintProblems>> files;
    for (ScriptProblem& problem : problems) {
        if (problem.source != QStringLiteral("blueprint") || problem.file.isEmpty()) {
            continue;
        }
        if (!files.contains(problem.file)) {
            files.emplace(problem.file, readBlueprintProblems(folder, problem.file));
        }
        const auto known = files.find(problem.file);
        if (known == files.end() || !known->second.has_value()) {
            continue;
        }
        const auto row = known->second->rows.find({problem.code, problem.graph, problem.node, problem.pin});
        if (row == known->second->rows.end()) {
            continue;
        }
        problem.message = rowText(row->second, "text");
        problem.title = rowText(row->second, "title");
        problem.pageTitle = rowText(row->second, "pageTitle");
    }
}

}

CheckOutcome parseCheckOutput(const QByteArray& output, const QString& folder)
{
    CheckOutcome outcome;
    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(output, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        return outcome;
    }
    const QJsonObject root = document.object();
    if (const QJsonValue failure = root.value(QStringLiteral("error")); failure.isString()) {
        outcome.failure = failure.toString();
        return outcome;
    }
    const QJsonValue problems = root.value(QStringLiteral("problems"));
    if (!problems.isArray()) {
        return outcome;
    }
    outcome.ran = true;
    const QDir base(folder);
    for (const QJsonValue& value : problems.toArray()) {
        const QJsonObject object = value.toObject();
        ScriptProblem problem;
        const QString given = object.value(QStringLiteral("file")).toString();
        problem.line = std::max(0, object.value(QStringLiteral("line")).toInt());
        problem.column = std::max(0, object.value(QStringLiteral("column")).toInt());
        problem.severity = object.value(QStringLiteral("severity")).toString() == u"warning" ? QStringLiteral("warning")
                                                                                            : QStringLiteral("error");
        problem.code = object.value(QStringLiteral("code")).toString();
        problem.message = object.value(QStringLiteral("message")).toString().simplified();
        for (const QJsonValue& argument : object.value(QStringLiteral("arguments")).toArray()) {
            problem.arguments.append(argument.toString());
        }
        problem.source = object.value(QStringLiteral("source")).toString();
        problem.graph = object.value(QStringLiteral("graph")).toString();
        problem.node = object.value(QStringLiteral("node")).toString();
        problem.pin = object.value(QStringLiteral("pin")).toString();
        if (!given.isEmpty()) {
            const QString absolute = QDir::cleanPath(base.absoluteFilePath(QDir::fromNativeSeparators(given)));
            const QString relative = base.relativeFilePath(absolute);
            problem.inside = !relative.isEmpty() && relative != u".." && !relative.startsWith(QStringLiteral("../")) &&
                             !QDir::isAbsolutePath(relative);
            problem.file = problem.inside ? relative : given;
        }
        outcome.problems.push_back(std::move(problem));
    }
    std::vector<std::pair<QString, int>> erased;
    for (const ScriptProblem& problem : outcome.problems) {
        if (problem.source == u"erase") {
            erased.emplace_back(problem.file, problem.line);
        }
    }
    std::erase_if(outcome.problems, [&erased](const ScriptProblem& problem) {
        if (problem.source != u"types") {
            return false;
        }
        return std::ranges::any_of(erased, [&problem](const std::pair<QString, int>& each) {
            return each.first == problem.file && each.second == problem.line;
        });
    });
    resolveBlueprintProblems(folder, outcome.problems);
    return outcome;
}

CheckVerdict checkVerdict(const CheckOutcome& outcome, bool stopped, bool crashed, const QByteArray& errors)
{
    if (stopped) {
        return {.end = CheckEnd::Stopped};
    }
    if (outcome.ran && !crashed) {
        return {.end = CheckEnd::Ran};
    }
    QString reason = outcome.failure;
    if (reason.isEmpty()) {
        reason = QString::fromUtf8(errors).trimmed().section(u'\n', 0, 0).trimmed();
    }
    if (reason.isEmpty() && crashed) {
        reason = QCoreApplication::translate("ScriptWorkbenchFiles", "it stopped unexpectedly");
    }
    return {.end = CheckEnd::DidNotFinish, .reason = reason};
}

}
