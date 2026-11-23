#include "BlueprintLabels.h"

#include <QCoreApplication>
#include <QString>
#include <QTranslator>

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

using gs::app::BlueprintLabels;

namespace {

struct Application {
    Application()
    {
        if (QCoreApplication::instance() == nullptr) {
            app = std::make_unique<QCoreApplication>(argc, argv.data());
        }
    }

    int argc = 1;
    std::vector<char*> argv{const_cast<char*>("gs_app_tests"), nullptr};
    std::unique_ptr<QCoreApplication> app;
};

class FakeTranslator final : public QTranslator
{
public:
    void add(const char* source, const QString& text, const char* disambiguation = nullptr)
    {
        m_entries.push_back({QString::fromUtf8(disambiguation == nullptr ? "" : disambiguation),
                             QString::fromUtf8(source), text});
    }

    [[nodiscard]] QString translate(const char* context, const char* sourceText, const char* disambiguation,
                                    int n) const override
    {
        Q_UNUSED(n);
        if (QString::fromUtf8(context) != QStringLiteral("Blueprint")) {
            return {};
        }
        const QString hint = QString::fromUtf8(disambiguation == nullptr ? "" : disambiguation);
        const QString source = QString::fromUtf8(sourceText);
        for (const Entry& entry : m_entries) {
            if (entry.hint == hint && entry.source == source) {
                return entry.text;
            }
        }
        return {};
    }

private:
    struct Entry {
        QString hint;
        QString source;
        QString text;
    };

    std::vector<Entry> m_entries;
};

std::string tailOf(std::string_view key)
{
    const std::size_t colon = key.find(':');
    return std::string(colon == std::string_view::npos ? key : key.substr(colon + 1));
}

}

TEST_CASE("R10 BP-APP-125 every blueprint key the editor shows has a text of its own")
{
    const Application application;
    const BlueprintLabels labels;
    const char* const keys[]{
        "section:graphs", "section:code", "page:events", "page:function", "page:machine",
        "page:state", "badge:dispatcher", "badge:start", "type:function", "type:machine",
        "type:state", "title:comment", "node:customEvent", "node:controlEvent", "node:entry",
        "node:stateEntry", "node:state", "node:expression", "node:retriggerableDelay",
        "node:stop", "node:unbindAll", "node:callEvent", "pin:event", "pin:ifTrue",
        "pin:ifFalse", "detail:loop", "detail:control", "detail:event", "detail:ownControl",
        "detail:switchOn", "detail:expression", "detail:noArguments", "detail:overload",
        "detail:random", "detail:startClosed", "detail:startIndex", "detail:variable",
        "problem:unknown", "notice:convert", "notice:entryKept", "name:customEvent",
        "name:machine", "name:graph", "name:dispatcher", "reason:alreadyConnected", "reason:self",
        "reason:count",
        "reason:lastGraph", "reason:notReady",
        "ref:structMake", "ref:structBreak", "ref:structSet", "detail:consumeScreen",
        "reason:optionUsed", "reason:optionOrder", "reason:caseNumber", "reason:caseTwice",
        "reason:clipboard", "reason:entryFixed", "reason:eventHere", "reason:fixedBlock",
        "reason:insertShape", "reason:kind", "reason:noEntry", "reason:promoteNoThen",
        "reason:pureBreakpoint", "reason:stateName", "reason:stateTaken",
        "reason:transitionExists", "reason:unknownNode", "reason:valueConnected",
        "reason:wrongPage", "diag:missingPin", "diag:badWire", "diag:defaultActionNotFirst",
        "diag:noControl", "diag:missingExternal", "diag:missingMachine", "diag:missingOption",
        "diag:missingState", "diag:entryCount",
    };

    for (const char* key : keys) {
        const std::string name(key);
        CAPTURE(name);
        const char* english = BlueprintLabels::source(key);
        REQUIRE(english != nullptr);
        const std::string shown = labels.text(key);
        CHECK_FALSE(shown.empty());
        CHECK(shown == labels.english(key));
        CHECK(shown != tailOf(key));
    }
}

TEST_CASE("R10 BP-APP-126 one English word with two meanings keeps its labels apart")
{
    const Application application;
    FakeTranslator translator;
    translator.add("Length", QStringLiteral("length"));
    translator.add("Length", QStringLiteral("length-size"), "collection size");
    translator.add("Length", QStringLiteral("length-time"), "timeline");
    translator.add("Add", QStringLiteral("add-sum"), "addition");
    translator.add("Add", QStringLiteral("add-collection"), "collection");
    translator.add("Reverse", QStringLiteral("reverse-list"), "list");
    translator.add("Reverse", QStringLiteral("reverse-timeline"), "timeline");
    translator.add("Set", QStringLiteral("set-collection"), "collection");
    translator.add("Set", QStringLiteral("set-value"), "setting a value");
    translator.add("Interface", QStringLiteral("interface-ui"));
    translator.add("Interface", QStringLiteral("interface-blueprint"), "blueprint interface");
    translator.add("Log", QStringLiteral("log"));
    translator.add("Loge", QStringLiteral("loge"));
    REQUIRE(QCoreApplication::installTranslator(&translator));

    const BlueprintLabels labels;
    CHECK(labels.text("node:arrayLength") == "length");
    CHECK(labels.text("pin:length") == "length");
    CHECK(labels.text("node:mapLength") == "length-size");
    CHECK(labels.text("node:setLength") == "length-size");
    CHECK(labels.text("detail:length") == "length-time");

    CHECK(labels.text("op:+") == "add-sum");
    CHECK(labels.text("node:arrayAdd") == "add-collection");
    CHECK(labels.text("node:mapAdd") == "add-collection");
    CHECK(labels.text("node:setAdd") == "add-collection");

    CHECK(labels.text("node:arrayReverse") == "reverse-list");
    CHECK(labels.text("pin:reverse") == "reverse-timeline");

    CHECK(labels.text("group:set") == "set-collection");
    CHECK(labels.text("pin:set") == "set-collection");
    CHECK(labels.text("variable:set") == "set-collection");
    CHECK(labels.text("ref:set") == "set-value");

    CHECK(labels.text("group:ui") == "interface-ui");
    CHECK(labels.text("badge:interface") == "interface-blueprint");
    CHECK(labels.text("detail:interface") == "interface-blueprint");

    CHECK(labels.text("group:log") == "log");
    CHECK(labels.text("node:math.log") == "loge");

    CHECK(labels.text("node:mapLength") != labels.text("node:arrayLength"));
    CHECK(labels.text("detail:length") != labels.text("node:arrayLength"));
    CHECK(labels.text("op:+") != labels.text("node:arrayAdd"));
    CHECK(labels.text("node:arrayReverse") != labels.text("pin:reverse"));
    CHECK(labels.text("ref:set") != labels.text("group:set"));
    CHECK(labels.text("badge:interface") != labels.text("group:ui"));
    CHECK(labels.text("node:math.log") != labels.text("group:log"));

    QCoreApplication::removeTranslator(&translator);
}
