#include "ScriptWorkbenchFiles.h"

#include "BlueprintApi.h"

#include <gs/bp/Api.h>
#include <gs/bp/Blueprint.h>
#include <gs/bp/Context.h>
#include <gs/bp/RuleText.h>

#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace gs::app {

namespace {

QString ruleMessage(const QString& code, const QStringList& arguments)
{
    std::vector<std::string> args;
    args.reserve(static_cast<std::size_t>(arguments.size()));
    for (const QString& argument : arguments) {
        args.push_back(argument.toStdString());
    }
    return QString::fromStdString(bp::ruleText(blueprintLabels(), code.toStdString(), args));
}

void renderBlueprintProblems(std::vector<ScriptProblem>& problems)
{
    for (ScriptProblem& problem : problems) {
        if (problem.source != QStringLiteral("blueprint") || problem.code.isEmpty()) {
            continue;
        }
        if (bp::ruleTemplate(problem.code.toStdString()).empty()) {
            continue;
        }
        problem.message = ruleMessage(problem.code, problem.arguments);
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
        problem.title = object.value(QStringLiteral("title")).toString();
        problem.pageTitle = object.value(QStringLiteral("pageTitle")).toString();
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
    renderBlueprintProblems(outcome.problems);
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
