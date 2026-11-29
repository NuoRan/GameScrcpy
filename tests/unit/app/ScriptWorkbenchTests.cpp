#include "BlueprintImports.h"
#include "BlueprintModel.h"
#include "QtConversions.h"
#include "ScriptHighlighter.h"
#include "ScriptWorkbenchApi.h"
#include "ScriptWorkbenchConsole.h"
#include "ScriptWorkbenchFiles.h"

#include <doctest/doctest.h>

#include <gs/bp/Asset.h>
#include <gs/bp/Context.h>
#include <gs/bp/Folder.h>
#include <gs/bp/Starter.h>
#include <gs/input/Profile.h>
#include <gs/script/Report.h>

#include <nlohmann/json.hpp>

#include <QByteArray>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTranslator>
#include <QVariantMap>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace gs::app;

namespace {

constexpr std::string_view kCompletions = R"json([
  {"label": "sleep", "kind": "function", "detail": "sleep(ms: number): Promise<void>",
   "documentation": "Waits without blocking other tasks.", "insertText": "sleep(${1:ms})"},
  {"label": "nextFrame", "kind": "function", "detail": "nextFrame(): Promise<void>",
   "documentation": "Waits until the next picture frame is shown.", "insertText": "nextFrame()"},
  {"label": "controls", "kind": "variable", "detail": "controls: Controls",
   "documentation": "The controls of the profile in use, by id.", "insertText": "controls"},
  {"label": "vars", "kind": "variable", "detail": "vars: Vars",
   "documentation": "The variables of the profile in use, by id.", "insertText": "vars"},
  {"label": "log", "kind": "namespace", "detail": "log", "documentation": "Lines in the script console.",
   "insertText": "log"},
  {"label": "log.info", "kind": "function", "detail": "log.info(...values: unknown[]): void",
   "documentation": "Writes an information line to the script console.", "insertText": "log.info()"},
  {"label": "time", "kind": "namespace", "detail": "time", "documentation": "The script clock.", "insertText": "time"},
  {"label": "touch", "kind": "namespace", "detail": "touch", "documentation": "Touches on the phone picture.",
   "insertText": "touch"},
  {"label": "touch.tap", "kind": "function",
   "detail": "touch.tap(x: number, y: number, durationMs?: number): Promise<void>",
   "documentation": "Taps the picture at a position.", "insertText": "touch.tap(${1:x}, ${2:y})"},
  {"label": "touch.swipe", "kind": "function",
   "detail": "touch.swipe(fromX: number, fromY: number, toX: number, toY: number, durationMs?: number): Promise<void>",
   "documentation": "Swipes from one position to another.", "insertText": "touch.swipe()"},
  {"label": "Component.name", "kind": "property", "detail": "readonly name: string",
   "documentation": "The name shown in the editor.", "insertText": "name"},
  {"label": "Component.trigger", "kind": "method", "detail": "trigger(): Promise<void>",
   "documentation": "Presses and releases the control.", "insertText": "trigger(${1})"},
  {"label": "Component.onPress", "kind": "method",
   "detail": "onPress(handler: (event: ControlEvent) => void | Promise<void>, options?: ListenOptions): Subscription",
   "documentation": "Starts a task each time the control's key goes down.", "insertText": "onPress(${1})"},
  {"label": "Component.onRelease", "kind": "method",
   "detail": "onRelease(handler: (event: ControlEvent) => void | Promise<void>, options?: ListenOptions): Subscription",
   "documentation": "Starts a task each time the control's key comes up.", "insertText": "onRelease(${1})"},
  {"label": "Variable.value", "kind": "property", "detail": "value: boolean", "documentation": "The current value.",
   "insertText": "value"},
  {"label": "Region", "kind": "type", "detail": "type Region", "documentation": "Part of the picture.",
   "insertText": "Region"}
])json";

constexpr std::string_view kDeclarations = R"ts(/** Part of the picture. */
type Region = { readonly x: number };

/** A control of the profile in use. */
interface Component {
    /**
     * The name shown in the editor.
     * @example log.info(controls.jump.name);
     */
    readonly name: string;

    /**
     * Starts a task each time the control's key goes down.
     * @example controls.jump.onPress(async () => { await controls.crouch.trigger(); });
     */
    onPress(handler: (event: ControlEvent) => void | Promise<void>, options?: ListenOptions): Subscription;
}

/**
 * Waits without blocking other tasks.
 * @param ms How long to wait, in milliseconds.
 * @since 1 (stable)
 * @example await sleep(500);
 */
declare function sleep(ms: number): Promise<void>;

/**
 * The controls of the profile in use, by id.
 * @example controls.jump.onPress(() => log.info("jump"));
 */
declare const controls: Controls;

/** Touches on the phone picture. */
declare namespace touch {
    /**
     * Taps the picture at a position.
     * @param x Horizontal position.
     * @since 1 (stable)
     * @example await touch.tap(0.5, 0.8);
     */
    function tap(x: number, y: number, durationMs?: number): Promise<void>;

    /**
     * Swipes from one position to another.
     * @example await touch.swipe(0.5, 0.8, 0.5, 0.2, 250);
     */
    function swipe(fromX: number, fromY: number, toX: number, toY: number, durationMs?: number): Promise<void>;
}
)ts";

ScriptSpan span(int start, int length, ScriptToken token)
{
    return {.start = start, .length = length, .token = token};
}

std::vector<ScriptSpan> spansOf(QStringView text, int state = kScriptPlain)
{
    return scriptLine(text, state).spans;
}

const ScriptApi& fixtureApi()
{
    static const ScriptApi api(kCompletions, kDeclarations);
    return api;
}

ProfileNames fixtureNames()
{
    return {.controls = {{.id = QStringLiteral("jump"), .detail = QStringLiteral("Jump · button")},
                         {.id = QStringLiteral("fire-2"), .detail = QStringLiteral("button")}},
            .states = {{.id = QStringLiteral("aiming"), .detail = QStringLiteral("Aiming")}}};
}

std::vector<CompletionItem> complete(QStringView line, bool asked = false)
{
    return completionsAt(fixtureApi(), fixtureNames(), line, static_cast<int>(line.size()), kScriptPlain, asked);
}

QStringList labelsOf(const std::vector<CompletionItem>& items)
{
    QStringList labels;
    for (const CompletionItem& item : items) {
        labels.append(item.label);
    }
    return labels;
}

void put(const QString& path, const QByteArray& bytes)
{
    REQUIRE(QDir().mkpath(QFileInfo(path).absolutePath()));
    QFile file(path);
    REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(file.write(bytes) == bytes.size());
}

QByteArray contentsOf(const QString& path)
{
    QFile file(path);
    REQUIRE(file.open(QIODevice::ReadOnly));
    return file.readAll();
}

QStringList pathsOf(const std::vector<ScriptFile>& files)
{
    QStringList paths;
    for (const ScriptFile& file : files) {
        paths.append(file.path);
    }
    return paths;
}

const ScriptFile& fileAt(const std::vector<ScriptFile>& files, const QString& path)
{
    const auto found = std::ranges::find(files, path, &ScriptFile::path);
    REQUIRE(found != files.end());
    return *found;
}

QString writeKeyDefault(const QString& folder, const gs::input::Profile& profile, const QString& control)
{
    const std::shared_ptr<const gs::bp::Context> environment = blueprintContext(folder, QString());
    REQUIRE(environment != nullptr);
    const gs::bp::FolderPlan plan = gs::bp::planKeyFile(std::filesystem::path(folder.toStdWString()), profile,
                                                        *environment, control.toStdString());
    REQUIRE(plan.problem.empty());
    REQUIRE(plan.write);
    put(QDir(folder).filePath(toQString(plan.file)), QByteArray::fromStdString(plan.contents));
    return toQString(plan.file);
}

QString rawTextOf(const QTextDocument& document)
{
    QString text = document.toRawText();
    text.replace(QChar(QChar::ParagraphSeparator), QChar(u'\n'));
    text.replace(QChar(QChar::LineSeparator), QChar(u'\n'));
    return text;
}

class EditedText final : public BlueprintText
{
public:
    explicit EditedText(const QString& text)
    {
        m_editor.setPlainText(text);
        m_editor.clearUndoRedoStacks();
    }

    [[nodiscard]] QString text() const override { return rawTextOf(m_editor); }
    bool edit(std::span<const TextChange>) override { return false; }
    [[nodiscard]] QTextDocument* editor() const override { return const_cast<QTextDocument*>(&m_editor); }

private:
    QTextDocument m_editor;
};

class PlainText final : public BlueprintText
{
public:
    explicit PlainText(QString text)
        : m_text(std::move(text))
    {
    }

    [[nodiscard]] QString text() const override { return m_text; }
    bool edit(std::span<const TextChange> changes) override
    {
        if (changes.size() != std::size_t{1} || changes.front().start != 0
            || changes.front().end != m_text.size()) {
            return false;
        }
        m_text = changes.front().text;
        return true;
    }
    [[nodiscard]] QTextDocument* editor() const override { return nullptr; }

private:
    QString m_text;
};

}

TEST_CASE("the script editor colours keywords, strings, numbers, comments and types after a colon (M9)")
{
    CHECK(spansOf(u"const x: number = 42; // done") ==
          std::vector{span(0, 5, ScriptToken::Keyword), span(9, 6, ScriptToken::Type), span(18, 2, ScriptToken::Number),
                      span(22, 7, ScriptToken::Comment)});
    CHECK(spansOf(u"log.info(\"a\", 'b', `c${d}`);") ==
          std::vector{span(9, 3, ScriptToken::String), span(14, 3, ScriptToken::String),
                      span(19, 7, ScriptToken::String)});
    CHECK(spansOf(u"controls.jump.type === \"button\"") == std::vector{span(23, 8, ScriptToken::String)});
    CHECK(spansOf(u"function f(a: string | null): Promise<void> {") ==
          std::vector{span(0, 8, ScriptToken::Keyword), span(14, 6, ScriptToken::Type), span(23, 4, ScriptToken::Type),
                      span(30, 7, ScriptToken::Type), span(38, 4, ScriptToken::Type)});
    CHECK(spansOf(u"const o = { x: found.x, ok: true };") ==
          std::vector{span(0, 5, ScriptToken::Keyword), span(28, 4, ScriptToken::Keyword)});
    CHECK(spansOf(u"x = 1_000 + 2.5e-3 + 10n + .5") ==
          std::vector{span(4, 5, ScriptToken::Number), span(12, 6, ScriptToken::Number),
                      span(21, 3, ScriptToken::Number), span(27, 2, ScriptToken::Number)});

    const ScriptLine opened = scriptLine(u"/* start", kScriptPlain);
    CHECK(opened.spans == std::vector{span(0, 8, ScriptToken::Comment)});
    CHECK(opened.state == kScriptInComment);
    const ScriptLine closed = scriptLine(u"end */ let y = 0x1F;", opened.state);
    CHECK(closed.spans ==
          std::vector{span(0, 6, ScriptToken::Comment), span(7, 3, ScriptToken::Keyword), span(15, 4, ScriptToken::Number)});
    CHECK(closed.state == kScriptPlain);

    const ScriptLine started = scriptLine(u"const t = `one", kScriptPlain);
    CHECK(started.spans == std::vector{span(0, 5, ScriptToken::Keyword), span(10, 4, ScriptToken::String)});
    CHECK(started.state == kScriptInTemplate);
    const ScriptLine ended = scriptLine(u"two` + 1", started.state);
    CHECK(ended.spans == std::vector{span(0, 4, ScriptToken::String), span(7, 1, ScriptToken::Number)});
    CHECK(ended.state == kScriptPlain);

    const ScriptLine unterminated = scriptLine(u"log.info(\"open", kScriptPlain);
    CHECK(unterminated.open);
    CHECK(unterminated.state == kScriptPlain);
}

TEST_CASE("completion stays quiet inside strings and comments (M9)")
{
    CHECK(insideLiteral(u"log.info(\"tou", kScriptPlain, 13));
    CHECK(insideLiteral(u"x // touch.", kScriptPlain, 11));
    CHECK(insideLiteral(u"abc", kScriptInTemplate, 2));
    CHECK(insideLiteral(u"a /* touch.", kScriptPlain, 11));
    CHECK_FALSE(insideLiteral(u"touch.", kScriptPlain, 6));
    CHECK_FALSE(insideLiteral(u"/* a */ touch.", kScriptPlain, 14));
    CHECK_FALSE(insideLiteral(u"\"done\" + to", kScriptPlain, 11));
}

TEST_CASE("the API list carries each entry's signature, description and example from the binding table (M9)")
{
    const ScriptApi& api = fixtureApi();
    const ApiEntry* tap = api.find(u"touch.tap");
    REQUIRE(tap != nullptr);
    CHECK(tap->owner == QStringLiteral("touch"));
    CHECK(tap->name == QStringLiteral("tap"));
    CHECK(tap->kind == QStringLiteral("function"));
    CHECK(tap->documentation == QStringLiteral("Taps the picture at a position."));
    CHECK(tap->example == QStringLiteral("await touch.tap(0.5, 0.8);"));
    CHECK(api.find(u"touch.swipe")->example == QStringLiteral("await touch.swipe(0.5, 0.8, 0.5, 0.2, 250);"));
    CHECK(api.find(u"sleep")->example == QStringLiteral("await sleep(500);"));
    CHECK(api.find(u"controls")->example == QStringLiteral("controls.jump.onPress(() => log.info(\"jump\"));"));
    CHECK(api.find(u"Component.name")->example == QStringLiteral("log.info(controls.jump.name);"));
    CHECK(api.find(u"Component.onPress")->example ==
          QStringLiteral("controls.jump.onPress(async () => { await controls.crouch.trigger(); });"));
    CHECK(api.find(u"touch")->example.isEmpty());
    CHECK(api.find(u"Region")->example.isEmpty());
    CHECK(api.find(u"missing") == nullptr);
    CHECK(api.isNamespace(u"touch"));
    CHECK_FALSE(api.isNamespace(u"sleep"));
    CHECK(api.list().size() == static_cast<qsizetype>(api.entries().size()));

    const ScriptApi& installed = ScriptApi::installed();
    const ApiEntry* real = installed.find(u"touch.tap");
    REQUIRE(real != nullptr);
    CHECK_FALSE(real->documentation.isEmpty());
    CHECK_FALSE(real->example.isEmpty());
    CHECK(installed.isNamespace(u"log"));
    CHECK(installed.find(u"Component.onPress") != nullptr);
}

TEST_CASE("completion offers namespaces, functions, values and the profile's controls and states (M9)")
{
    const std::vector<CompletionItem> tap = complete(u"await touch.ta");
    REQUIRE(tap.size() == 1);
    CHECK(tap[0].label == QStringLiteral("tap"));
    CHECK(tap[0].kind == QStringLiteral("function"));
    CHECK(tap[0].detail == QStringLiteral("(x: number, y: number, durationMs?: number): Promise<void>"));
    CHECK(tap[0].documentation == QStringLiteral("Taps the picture at a position."));
    CHECK(tap[0].insert == QStringLiteral("tap()"));
    CHECK(tap[0].from == 12);
    CHECK(tap[0].caret == 4);

    CHECK(labelsOf(complete(u"touch.")) == QStringList{QStringLiteral("swipe"), QStringLiteral("tap")});
    const std::vector<CompletionItem> sleep = complete(u"sl");
    REQUIRE(sleep.size() == 1);
    CHECK(sleep[0].insert == QStringLiteral("sleep()"));
    CHECK(sleep[0].caret == 6);
    CHECK(sleep[0].from == 0);
    const std::vector<CompletionItem> frame = complete(u"    await nextF");
    REQUIRE(frame.size() == 1);
    CHECK(frame[0].insert == QStringLiteral("nextFrame()"));
    CHECK(frame[0].caret == 11);
    CHECK(frame[0].from == 10);
    const std::vector<CompletionItem> log = complete(u"lo");
    REQUIRE(log.size() == 1);
    CHECK(log[0].kind == QStringLiteral("namespace"));
    CHECK(log[0].insert == QStringLiteral("log"));
    CHECK(log[0].detail.isEmpty());
    CHECK(complete(u"log").empty());
    CHECK(labelsOf(complete(u"log", true)) == QStringList{QStringLiteral("log")});
    CHECK(complete(u"t").empty());
    CHECK(labelsOf(complete(u"t", true)) == QStringList{QStringLiteral("time"), QStringLiteral("touch")});

    const std::vector<CompletionItem> jump = complete(u"controls.ju");
    REQUIRE(jump.size() == 1);
    CHECK(jump[0].label == QStringLiteral("jump"));
    CHECK(jump[0].kind == QStringLiteral("control"));
    CHECK(jump[0].detail == QStringLiteral("Jump · button"));
    CHECK(jump[0].insert == QStringLiteral("jump"));
    CHECK(jump[0].from == 9);
    const std::vector<CompletionItem> ids = complete(u"controls.");
    REQUIRE(labelsOf(ids) == QStringList{QStringLiteral("fire-2"), QStringLiteral("jump")});
    CHECK(ids[0].insert == QStringLiteral("[\"fire-2\"]"));
    CHECK(ids[0].from == 8);
    CHECK(ids[0].caret == 10);
    const std::vector<CompletionItem> press = complete(u"controls.jump.on");
    REQUIRE(labelsOf(press) == QStringList{QStringLiteral("onPress"), QStringLiteral("onRelease")});
    CHECK(press[0].insert == QStringLiteral("onPress()"));
    CHECK(press[0].caret == 8);
    CHECK(press[0].from == 14);
    CHECK(labelsOf(complete(u"controls.jump.tr")) == QStringList{QStringLiteral("trigger")});
    CHECK(labelsOf(complete(u"vars.aim")) == QStringList{QStringLiteral("aiming")});
    const std::vector<CompletionItem> value = complete(u"vars.aiming.va");
    REQUIRE(value.size() == 1);
    CHECK(value[0].insert == QStringLiteral("value"));
    CHECK(value[0].caret == 5);

    CHECK(complete(u"log.info(\"touch.ta").empty());
    CHECK(complete(u"// touch.ta").empty());
    CHECK(complete(u"x.ta").empty());
    CHECK(complete(u"a.b.c").empty());
    CHECK(complete(u"Touch.ta").empty());
    CHECK(complete(u"1.5").empty());
    CHECK(labelsOf(complete(u"...lo")) == QStringList{QStringLiteral("log")});
}

TEST_CASE("completion and the API page show the descriptions in the interface language, names and signatures as written (ADR-0065)")
{
    class Translator final : public QTranslator
    {
    public:
        Translator() { QCoreApplication::installTranslator(this); }
        ~Translator() override { QCoreApplication::removeTranslator(this); }

        [[nodiscard]] bool isEmpty() const override { return false; }

        [[nodiscard]] QString translate(const char* context, const char* sourceText, const char*, int) const override
        {
            if (std::string_view(context) != "ScriptApi") {
                return {};
            }
            return QStringLiteral("译：") + QString::fromUtf8(sourceText);
        }
    };

    int argc = 1;
    char name[] = "test";
    std::array<char*, 2> argv{name, nullptr};
    std::unique_ptr<QCoreApplication> app;
    if (QCoreApplication::instance() == nullptr) {
        app = std::make_unique<QCoreApplication>(argc, argv.data());
    }
    const Translator translator;

    const std::vector<CompletionItem> tap = complete(u"await touch.ta");
    REQUIRE(tap.size() == 1);
    CHECK(tap[0].label == QStringLiteral("tap"));
    CHECK(tap[0].detail == QStringLiteral("(x: number, y: number, durationMs?: number): Promise<void>"));
    CHECK(tap[0].documentation == QStringLiteral("译：Taps the picture at a position."));

    const QVariantList list = fixtureApi().list();
    const auto entry = std::ranges::find_if(list, [](const QVariant& value) {
        return value.toMap().value(QStringLiteral("label")).toString() == QStringLiteral("touch.tap");
    });
    REQUIRE(entry != list.end());
    CHECK(entry->toMap().value(QStringLiteral("documentation")).toString() ==
          QStringLiteral("译：Taps the picture at a position."));
    CHECK(entry->toMap().value(QStringLiteral("example")).toString() == QStringLiteral("await touch.tap(0.5, 0.8);"));
    CHECK(fixtureApi().find(u"touch.tap")->documentation == QStringLiteral("Taps the picture at a position."));
}

TEST_CASE("the file tree hides dot-names, node_modules and types and keeps folders first (M9)")
{
    CHECK_FALSE(shownInTree(u".git"));
    CHECK_FALSE(shownInTree(u".hidden.ts"));
    CHECK_FALSE(shownInTree(u"node_modules"));
    CHECK_FALSE(shownInTree(u"types"));
    CHECK_FALSE(shownInTree(QStringView{}));
    CHECK_FALSE(shownInTree(u"logic.blueprint.json"));
    CHECK(shownInTree(u"res"));
    CHECK(shownInTree(u"logic.ts"));

    CHECK(fileKindOf(u"logic.ts") == ScriptFileKind::Code);
    CHECK(fileKindOf(u"lib/a.mts") == ScriptFileKind::Code);
    CHECK(fileKindOf(u"old.JS") == ScriptFileKind::Code);
    CHECK(fileKindOf(u"res/chest.PNG") == ScriptFileKind::Image);
    CHECK(fileKindOf(u"profile.json") == ScriptFileKind::Profile);
    CHECK(fileKindOf(u"lib/profile.json") == ScriptFileKind::Text);
    CHECK(fileKindOf(u"README.md") == ScriptFileKind::Text);
    CHECK(fileKindOf(u"data.bin") == ScriptFileKind::Other);
    CHECK(fileKindOf(u"Makefile") == ScriptFileKind::Other);

    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    for (const char* name : {"profile.json", "logic.ts", "README.md", "tsconfig.json", "lib/helper.ts",
                             "lib/deep/more.ts", "res/chest.png", ".git/config", ".hidden.ts", "logic.blueprint.json",
                             "node_modules/pkg/index.js", "types/gamescrcpy.d.ts"}) {
        put(dir.filePath(QString::fromLatin1(name)), "x");
    }
    const std::vector<ScriptFile> files = scriptFiles(dir.path(), {});
    CHECK(pathsOf(files) == QStringList{QStringLiteral("lib"), QStringLiteral("lib/deep"),
                                        QStringLiteral("lib/deep/more.ts"), QStringLiteral("lib/helper.ts"),
                                        QStringLiteral("res"), QStringLiteral("res/chest.png"),
                                        QStringLiteral("logic.ts"), QStringLiteral("profile.json"),
                                        QStringLiteral("README.md"), QStringLiteral("tsconfig.json")});
    CHECK(fileAt(files, QStringLiteral("lib")).folder);
    CHECK(fileAt(files, QStringLiteral("lib")).open);
    CHECK(fileAt(files, QStringLiteral("lib")).depth == 0);
    CHECK(fileAt(files, QStringLiteral("lib/deep/more.ts")).depth == 2);
    CHECK(fileAt(files, QStringLiteral("lib/helper.ts")).name == QStringLiteral("helper.ts"));
    CHECK(fileAt(files, QStringLiteral("res/chest.png")).kind == ScriptFileKind::Image);
    CHECK(fileAt(files, QStringLiteral("profile.json")).kind == ScriptFileKind::Profile);
    CHECK_FALSE(fileAt(files, QStringLiteral("logic.ts")).folder);

    const std::vector<ScriptFile> folded = scriptFiles(dir.path(), QSet<QString>{QStringLiteral("lib")});
    CHECK(pathsOf(folded) == QStringList{QStringLiteral("lib"), QStringLiteral("res"), QStringLiteral("res/chest.png"),
                                         QStringLiteral("logic.ts"), QStringLiteral("profile.json"),
                                         QStringLiteral("README.md"), QStringLiteral("tsconfig.json")});
    CHECK_FALSE(fileAt(folded, QStringLiteral("lib")).open);

    QStringList watched = watchedFolders(dir.path());
    for (QString& path : watched) {
        path = QDir(dir.path()).relativeFilePath(path);
    }
    watched.sort();
    CHECK(watched == QStringList{QStringLiteral("."), QStringLiteral("lib"), QStringLiteral("lib/deep"),
                                 QStringLiteral("res")});
    CHECK(logicEntryIn(dir.path()) == QStringLiteral("logic.ts"));
}

TEST_CASE("R11: the type checker's diagnostics on a line the eraser already named are dropped, whatever their code")
{
    const CheckOutcome outcome = parseCheckOutput(
        QByteArrayLiteral(R"({"ok": false, "problems": [
  {"file": "library.ts", "line": 22, "column": 8, "severity": "error", "code": "GS0001",
   "message": "enum cannot be used; use a const object or a union of literal types instead", "source": "erase"},
  {"file": "library.ts", "line": 22, "column": 13, "severity": "error", "code": "TS1294",
   "message": "This syntax is not allowed when 'erasableSyntaxOnly' is enabled.", "source": "types"},
  {"file": "library.ts", "line": 22, "column": 15, "severity": "error", "code": "TS1005",
   "message": "'}' expected.", "source": "types"},
  {"file": "library.ts", "line": 30, "column": 5, "severity": "error", "code": "TS1294",
   "message": "This syntax is not allowed when 'erasableSyntaxOnly' is enabled.", "source": "types"}]})"),
        QStringLiteral("C:/Profiles/demo"));
    REQUIRE(outcome.ran);
    REQUIRE(outcome.problems.size() == 2);
    CHECK(outcome.problems[0].code == QStringLiteral("GS0001"));
    CHECK(outcome.problems[0].line == 22);
    CHECK(outcome.problems[1].code == QStringLiteral("TS1294"));
    CHECK(outcome.problems[1].line == 30);
}

TEST_CASE("R11: a run failure is listed next to the check problem of the same line unless both are the same problem")
{
    ScriptProblem checked;
    checked.file = QStringLiteral("library.ts");
    checked.inside = true;
    checked.line = 22;
    checked.column = 8;
    checked.severity = QStringLiteral("error");
    checked.code = QStringLiteral("GS0001");
    checked.message = QStringLiteral("enum cannot be used; use a const object or a union of literal types instead");
    checked.source = QStringLiteral("erase");

    ScriptProblem same = checked;
    same.message = QStringLiteral("SyntaxError: GS0001 enum cannot be used");
    same.source = QStringLiteral("run");

    const std::vector<ScriptProblem> merged = mergedProblems({checked}, {same});
    REQUIRE(merged.size() == 2);
    CHECK(merged[0].source == QStringLiteral("erase"));
    CHECK(merged[1].source == QStringLiteral("run"));

    ScriptProblem repeat = checked;
    repeat.source = QStringLiteral("run");
    const std::vector<ScriptProblem> once = mergedProblems({checked}, {repeat});
    REQUIRE(once.size() == 1);
    CHECK(once.front().source == QStringLiteral("erase"));

    ScriptProblem elsewhere = same;
    elsewhere.file = QStringLiteral("task.ts");
    elsewhere.line = 8;
    const std::vector<ScriptProblem> both = mergedProblems({checked}, {same, elsewhere});
    REQUIRE(both.size() == 3);
    CHECK(both[0].source == QStringLiteral("erase"));
    CHECK(both[1].file == QStringLiteral("library.ts"));
    CHECK(both[2].file == QStringLiteral("task.ts"));
    CHECK(both[2].source == QStringLiteral("run"));
}

TEST_CASE("R10: a code component's interface tab lists its own @blueprintEvent methods")
{
    const std::string text =
        "export default class Combo extends Tap {\n"
        "    /** Runs when a combo lands. @blueprintEvent */\n"
        "    onCombo(hits: number): void {}\n"
        "    /** How strong the next hit is. @blueprintEvent */\n"
        "    strength(level: number): number { return level * 2; }\n"
        "    /** @blueprintEvent */\n"
        "    async landLater(ms: number, depth?: number): Promise<void> { await sleep(ms); }\n"
        "    plain(): void {}\n"
        "}\n";
    const QVariantList own = ownBlueprintEvents(text, QStringLiteral("NOTE"));
    REQUIRE(own.size() == 3);
    const QVariantMap first = own[0].toMap();
    CHECK(first.value(QStringLiteral("label")).toString() == QStringLiteral("onCombo"));
    CHECK(first.value(QStringLiteral("kind")).toString() == QStringLiteral("method"));
    CHECK(first.value(QStringLiteral("detail")).toString() == QStringLiteral("(hits: number): void"));
    CHECK(first.value(QStringLiteral("documentation")).toString() ==
          QStringLiteral("Runs when a combo lands. NOTE"));
    const QVariantMap second = own[1].toMap();
    CHECK(second.value(QStringLiteral("label")).toString() == QStringLiteral("strength"));
    CHECK(second.value(QStringLiteral("detail")).toString() == QStringLiteral("(level: number): number"));
    CHECK(second.value(QStringLiteral("documentation")).toString() ==
          QStringLiteral("How strong the next hit is. NOTE"));
    const QVariantMap third = own[2].toMap();
    CHECK(third.value(QStringLiteral("label")).toString() == QStringLiteral("landLater"));
    CHECK(third.value(QStringLiteral("detail")).toString() ==
          QStringLiteral("(ms: number, depth?: number): Promise<void>"));
    CHECK(third.value(QStringLiteral("documentation")).toString() == QStringLiteral("NOTE"));
    CHECK(ownBlueprintEvents("export default class Empty {}\n", QStringLiteral("NOTE")).isEmpty());
}

TEST_CASE("problems come from the recorded gs check --json output, placed inside the profile folder (M9)")
{
    const CheckOutcome outcome =
        parseCheckOutput(contentsOf(QStringLiteral(GS_APP_TEST_DATA_DIR "/script-check.json")),
                         QStringLiteral("C:/Profiles/demo"));
    REQUIRE(outcome.ran);
    CHECK(outcome.failure.isEmpty());
    REQUIRE(outcome.problems.size() == 6);
    const ScriptProblem& erase = outcome.problems[0];
    CHECK(erase.file == QStringLiteral("src/main.ts"));
    CHECK(erase.inside);
    CHECK(erase.line == 1);
    CHECK(erase.column == 1);
    CHECK(erase.severity == QStringLiteral("error"));
    CHECK(erase.code == QStringLiteral("GS0001"));
    CHECK(erase.source == QStringLiteral("erase"));
    const ScriptProblem& types = outcome.problems[1];
    CHECK(types.line == 2);
    CHECK(types.column == 7);
    CHECK(types.code == QStringLiteral("TS2322"));
    CHECK(types.message == QStringLiteral("Type 'string' is not assignable to type 'number'."));
    const ScriptProblem& loop = outcome.problems[2];
    CHECK(loop.file == QStringLiteral("lib/loop.ts"));
    CHECK(loop.severity == QStringLiteral("warning"));
    CHECK(loop.code == QStringLiteral("GS-CHECK-101"));
    const ScriptProblem& absolute = outcome.problems[3];
    CHECK(absolute.file == QStringLiteral("logic.ts"));
    CHECK(absolute.inside);
    CHECK(absolute.message == QStringLiteral("Property 'tapp' does not exist on type 'typeof touch'. Did you mean 'tap'?"));
    const ScriptProblem& outside = outcome.problems[4];
    CHECK_FALSE(outside.inside);
    CHECK(outside.file == QStringLiteral("../../Temp/gs-check-1234/profile.d.ts"));
    const ScriptProblem& general = outcome.problems[5];
    CHECK_FALSE(general.inside);
    CHECK(general.file.isEmpty());
    CHECK(general.line == 0);
    CHECK(general.code == QStringLiteral("GS-CHECK-001"));

    const CheckOutcome clean = parseCheckOutput(QByteArrayLiteral("{\n  \"ok\": true,\n  \"problems\": []\n}\n"),
                                                QStringLiteral("C:/Profiles/demo"));
    CHECK(clean.ran);
    CHECK(clean.problems.empty());
    const CheckOutcome failed = parseCheckOutput(
        QByteArrayLiteral(R"({"ok": false, "error": "cannot create a temporary folder", "diagnostics": []})"),
        QStringLiteral("C:/Profiles/demo"));
    CHECK_FALSE(failed.ran);
    CHECK(failed.failure == QStringLiteral("cannot create a temporary folder"));
    const CheckOutcome garbled = parseCheckOutput(QByteArrayLiteral("usage: gs check <folder> [--json]\n"),
                                                  QStringLiteral("C:/Profiles/demo"));
    CHECK_FALSE(garbled.ran);
    CHECK(garbled.failure.isEmpty());
}

TEST_CASE("R11: a check counts as run only when it parsed and the process ended normally")
{
    CheckOutcome clean;
    clean.ran = true;
    CHECK(checkVerdict(clean, false, false, {}).end == CheckEnd::Ran);
    CHECK(checkVerdict(clean, false, false, {}).reason.isEmpty());

    CHECK(checkVerdict(clean, true, true, {}).end == CheckEnd::Stopped);

    CheckOutcome crashed = clean;
    const CheckVerdict hit = checkVerdict(crashed, false, true, {});
    CHECK(hit.end == CheckEnd::DidNotFinish);
    CHECK(hit.reason == QStringLiteral("it stopped unexpectedly"));

    CheckOutcome notRun;
    notRun.failure = QStringLiteral("cannot create a temporary folder");
    const CheckVerdict refused = checkVerdict(notRun, false, false, {});
    CHECK(refused.end == CheckEnd::DidNotFinish);
    CHECK(refused.reason == QStringLiteral("cannot create a temporary folder"));

    CheckOutcome garbled;
    const CheckVerdict quiet = checkVerdict(garbled, false, true, QByteArrayLiteral("tsc: something\nmore\n"));
    CHECK(quiet.end == CheckEnd::DidNotFinish);
    CHECK(quiet.reason == QStringLiteral("tsc: something"));

    const CheckVerdict unknown = checkVerdict(garbled, false, false, {});
    CHECK(unknown.end == CheckEnd::DidNotFinish);
    CHECK(unknown.reason.isEmpty());
}

TEST_CASE("R12: a blueprint problem from gs check is worded from its code and arguments without reading the file")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QByteArray output = QByteArrayLiteral(
        R"({"ok": false, "problems": [ {"file": "logic.gsbp", "line": 0, "column": 0, "severity": "error", )"
        R"("code": "bp.requiredPin", "message": "“Image” needs a value or a wire", "source": "blueprint", )"
        R"("arguments": ["Image"], "graph": "g1", "node": "n2", "pin": "image", )"
        R"("title": "Find Image", "pageTitle": "Events"} ]})");
    const CheckOutcome outcome = parseCheckOutput(output, dir.path());
    REQUIRE(outcome.problems.size() == 1);
    const ScriptProblem& problem = outcome.problems[0];
    CHECK(problem.graph == QStringLiteral("g1"));
    CHECK(problem.node == QStringLiteral("n2"));
    CHECK(problem.pin == QStringLiteral("image"));
    CHECK(problem.code == QStringLiteral("bp.requiredPin"));
    CHECK(problem.title == QStringLiteral("Find Image"));
    CHECK(problem.pageTitle == QStringLiteral("Events"));
    CHECK(problem.message == QStringLiteral("“Image” needs a value or a wire"));
    CHECK_FALSE(problem.message.contains(QStringLiteral("diag:")));
    CHECK_FALSE(problem.message.contains(QStringLiteral("n2")));
    CHECK_FALSE(problem.title.contains(QStringLiteral("n2")));
    CHECK_FALSE(problem.pageTitle.contains(QStringLiteral("g1")));
}

TEST_CASE("Add logic writes a starter logic.ts and the tsconfig.json of gs new --profile, and never overwrites (M9)")
{
    CHECK(starterLogic({}) == QStringLiteral("log.info(\"profile logic loaded\");\n"));
    CHECK(starterLogic({QStringLiteral("jump"), QStringLiteral("fire")}) ==
          QStringLiteral("log.info(\"profile logic loaded\");\n\ncontrols.jump.onPress(async () => {\n"
                         "    log.info(\"pressed\", controls.jump.name);\n});\n"));

    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    put(dir.filePath(QStringLiteral("profile.json")), R"({"format":"gamescrcpy.profile","version":3})");
    const QStringList ids{QStringLiteral("dash-move"), QStringLiteral("jump")};
    CHECK(logicEntryIn(dir.path()).isEmpty());
    CHECK(writeStarterLogic(dir.path(), ids) == LogicWrite::Written);
    CHECK(logicEntryIn(dir.path()) == QStringLiteral("logic.ts"));
    const QByteArray logic = contentsOf(dir.filePath(QStringLiteral("logic.ts")));
    CHECK(logic == QByteArrayLiteral("log.info(\"profile logic loaded\");\n\ncontrols[\"dash-move\"].onPress(async () => {\n"
                                     "    log.info(\"pressed\", controls[\"dash-move\"].name);\n});\n"));
    const QByteArray tsconfig = contentsOf(dir.filePath(QStringLiteral("tsconfig.json")));
    CHECK(tsconfig == profileTsconfig());
    const QJsonObject config = QJsonDocument::fromJson(tsconfig).object();
    CHECK(config.value(QStringLiteral("include")).toArray() ==
          QJsonArray{QStringLiteral("**/*.ts"), QStringLiteral("**/*.mts")});
    CHECK(config.value(QStringLiteral("exclude")).toArray() == QJsonArray{QStringLiteral("node_modules")});
    const QJsonObject options = config.value(QStringLiteral("compilerOptions")).toObject();
    CHECK(options.value(QStringLiteral("target")).toString() == QStringLiteral("es2023"));
    CHECK(options.value(QStringLiteral("moduleDetection")).toString() == QStringLiteral("force"));
    CHECK(options.value(QStringLiteral("strict")).toBool());
    CHECK(options.value(QStringLiteral("noEmit")).toBool());
    CHECK(options.value(QStringLiteral("erasableSyntaxOnly")).toBool());
    CHECK(options.value(QStringLiteral("verbatimModuleSyntax")).toBool());
    CHECK(options.value(QStringLiteral("allowImportingTsExtensions")).toBool());
    CHECK(options.value(QStringLiteral("allowArbitraryExtensions")).toBool());
    CHECK(options.value(QStringLiteral("rootDirs")).toArray() ==
          QJsonArray{QStringLiteral("."), QStringLiteral("types/blueprints")});
    CHECK(tsconfig.endsWith("}\n"));

    put(dir.filePath(QStringLiteral("logic.ts")), "log.info(\"mine\");\n");
    CHECK(writeStarterLogic(dir.path(), ids) == LogicWrite::Exists);
    CHECK(contentsOf(dir.filePath(QStringLiteral("logic.ts"))) == QByteArrayLiteral("log.info(\"mine\");\n"));

    QTemporaryDir own;
    REQUIRE(own.isValid());
    put(own.filePath(QStringLiteral("tsconfig.json")), "{}\n");
    put(own.filePath(QStringLiteral("logic.js")), "log.info(\"js\");\n");
    CHECK(writeStarterLogic(own.path(), {}) == LogicWrite::Exists);
    CHECK(logicEntryIn(own.path()) == QStringLiteral("logic.js"));
    QFile::remove(own.filePath(QStringLiteral("logic.js")));
    CHECK(writeStarterLogic(own.path(), {}) == LogicWrite::Written);
    CHECK(contentsOf(own.filePath(QStringLiteral("tsconfig.json"))) == QByteArrayLiteral("{}\n"));
    CHECK(contentsOf(own.filePath(QStringLiteral("logic.ts"))) == QByteArrayLiteral("log.info(\"profile logic loaded\");\n"));
}

TEST_CASE("ADR-0091 00:5x a component's new file starts with its key events, each keeping the component's own press")
{
    CHECK(controlStarter(QStringLiteral("jump"), QStringLiteral("Tap")) ==
          QStringLiteral("controls.jump.onPress(() => {\n}, { consume: false });\n"));
    CHECK(controlStarter(QStringLiteral("fire"), QStringLiteral("Hold")) ==
          QStringLiteral("controls.fire.onPress(() => {\n}, { consume: false });\n"
                         "controls.fire.onRelease(() => {\n}, { consume: false });\n"));
    CHECK(controlStarter(QStringLiteral("dash-move"), QStringLiteral("Swipe")) ==
          QStringLiteral("controls[\"dash-move\"].onPress(() => {\n}, { consume: false });\n"));
    CHECK(controlStarter(QStringLiteral("look"), QStringLiteral("Camera")).isEmpty());
    CHECK(controlStarter(QStringLiteral("wheel"), QStringLiteral("ActionWheel")).isEmpty());
}

TEST_CASE("a new file is a .ts module with a safe name inside the profile folder (M9)")
{
    QString problem;
    CHECK(checkedFileName(QStringLiteral("helper"), problem) == QStringLiteral("helper.ts"));
    CHECK(problem.isEmpty());
    CHECK(checkedFileName(QStringLiteral("lib/util.ts"), problem) == QStringLiteral("lib/util.ts"));
    CHECK(checkedFileName(QStringLiteral("  shared.mts "), problem) == QStringLiteral("shared.mts"));
    CHECK(checkedFileName(QStringLiteral("lib\\Tools"), problem) == QStringLiteral("lib/Tools.ts"));
    for (const char* refused : {"", "   ", "/abs", "../outside", "lib//x", "a:b", "what?", "dot.", ".hidden",
                                "types/x", "node_modules/x"}) {
        problem.clear();
        CHECK(checkedFileName(QString::fromLatin1(refused), problem).isEmpty());
        CHECK_FALSE(problem.isEmpty());
    }
}

TEST_CASE("the console keeps the last 1000 lines of each phone and clears only the shown logic's lines (M9)")
{
    LogicConsole console;
    const QString folder = QStringLiteral("C:/Profiles/Demo");
    const QString other = QStringLiteral("C:/Profiles/Other");
    for (int i = 0; i < 1005; ++i) {
        console.append(QStringLiteral("phone-a"), LogicReport{.text = QString::number(i), .folder = folder});
    }
    console.append(QStringLiteral("phone-b"), LogicReport{.text = QStringLiteral("elsewhere"), .folder = folder});
    const std::vector<LogicReport> lines = console.lines(QStringLiteral("phone-a"), QStringLiteral("c:\\profiles\\demo\\"));
    REQUIRE(lines.size() == LogicConsole::kMostLines);
    CHECK(lines.front().text == QStringLiteral("5"));
    CHECK(lines.back().text == QStringLiteral("1004"));
    CHECK(console.dropped(QStringLiteral("phone-a"), folder) == 5);
    CHECK(console.dropped(QStringLiteral("phone-a"), other) == 0);

    console.append(QStringLiteral("phone-a"), LogicReport{.text = QStringLiteral("other logic"), .folder = other});
    CHECK(console.size(QStringLiteral("phone-a")) == LogicConsole::kMostLines + 1);
    CHECK(console.lines(QStringLiteral("phone-a"), folder).size() == LogicConsole::kMostLines);
    CHECK(console.lines(QStringLiteral("phone-a"), other).size() == 1);
    CHECK(console.dropped(QStringLiteral("phone-a"), folder) == 5);

    console.clear(QStringLiteral("phone-a"), folder);
    CHECK(console.lines(QStringLiteral("phone-a"), folder).empty());
    CHECK(console.dropped(QStringLiteral("phone-a"), folder) == 0);
    CHECK(console.lines(QStringLiteral("phone-a"), other).size() == 1);
    CHECK(console.lines(QStringLiteral("phone-b"), folder).size() == 1);
    CHECK(console.lines(QStringLiteral("phone-c"), folder).empty());
    CHECK(console.size(QStringLiteral("phone-c")) == 0);

    CHECK(sameFolder(QStringLiteral("D:/a/B"), QStringLiteral("d:\\A\\b")));
    CHECK_FALSE(sameFolder(QStringLiteral("D:/a/B"), QStringLiteral("D:/a/C")));
    CHECK_FALSE(sameFolder(QString(), QString()));
}

TEST_CASE("R12: one logic's log fills up without pushing another logic's lines out of the console")
{
    LogicConsole console;
    const QString busy = QStringLiteral("C:/Profiles/Busy");
    const QString editor = QStringLiteral("C:/Profiles/Editor");
    console.append(QStringLiteral("phone-a"), LogicReport{.text = QStringLiteral("the editor's line"), .folder = editor});
    for (int i = 0; i < LogicConsole::kMostLines + 20; ++i) {
        console.append(QStringLiteral("phone-a"), LogicReport{.text = QString::number(i), .folder = busy});
    }
    const std::vector<LogicReport> shown = console.lines(QStringLiteral("phone-a"), editor);
    REQUIRE(shown.size() == 1);
    CHECK(shown.front().text == QStringLiteral("the editor's line"));
    CHECK(console.dropped(QStringLiteral("phone-a"), busy) == 20);
    CHECK(console.dropped(QStringLiteral("phone-a"), editor) == 0);
    CHECK(console.lines(QStringLiteral("phone-a"), busy).size() == LogicConsole::kMostLines);
}

TEST_CASE("ADR-0091: the code that uses a component in logic names it the way the logic reaches it, with the cursor inside")
{
    const gs::app::LogicSnippet plain = gs::app::referenceSnippet(QStringLiteral("jump"));
    CHECK(plain.text == QStringLiteral("controls.jump.onPress(async () => {\n    \n});\n"));
    CHECK(plain.text.left(plain.caret).endsWith(QStringLiteral("{\n    ")));
    CHECK(gs::app::referenceSnippet(QStringLiteral("fire-2")).text.startsWith(QStringLiteral("controls[\"fire-2\"].onPress(")));
}

TEST_CASE("ADR-0091: a task folder's task.ts is its logic entry")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    QFile task(QDir(dir.path()).filePath(QStringLiteral("task.ts")));
    REQUIRE(task.open(QIODevice::WriteOnly));
    task.write("export default class A extends Task { async run() {} }\n");
    task.close();
    CHECK(gs::app::logicEntryIn(dir.path()) == QStringLiteral("task.ts"));
}

TEST_CASE("R12: opening finishes once the files are read and the blueprints are compiled, with no phone in the steps at all")
{
    const OpeningState done = openingStateOf(true, true, false);
    CHECK(done.done);
    CHECK(done.step == OpeningStep::None);

    const OpeningState reading = openingStateOf(true, false, false);
    CHECK_FALSE(reading.done);
    CHECK(reading.step == OpeningStep::Reading);

    const OpeningState compiling = openingStateOf(true, true, true);
    CHECK_FALSE(compiling.done);
    CHECK(compiling.step == OpeningStep::Compiling);

    const OpeningState noLogic = openingStateOf(false, false, false);
    CHECK(noLogic.done);
    CHECK(noLogic.step == OpeningStep::None);

    CHECK(openingStepName(OpeningStep::Reading) == QStringLiteral("reading"));
    CHECK(openingStepName(OpeningStep::Compiling) == QStringLiteral("compiling"));
    CHECK(openingStepName(OpeningStep::None).isEmpty());

    const QVariantMap finished = openingProgressOf(done, QStringLiteral("aa"));
    CHECK(finished.value(QStringLiteral("done")).toBool());
    CHECK(finished.value(QStringLiteral("step")).toString().isEmpty());
    CHECK(finished.value(QStringLiteral("index")).toInt() == 2);
    CHECK(finished.value(QStringLiteral("count")).toInt() == 2);
    CHECK(finished.value(QStringLiteral("name")).toString() == QStringLiteral("aa"));

    const QVariantMap started = openingProgressOf(reading, QStringLiteral("aa"));
    CHECK_FALSE(started.value(QStringLiteral("done")).toBool());
    CHECK(started.value(QStringLiteral("step")).toString() == QStringLiteral("reading"));
    CHECK(started.value(QStringLiteral("index")).toInt() == 1);

    const QVariantMap compilingNow = openingProgressOf(compiling, QStringLiteral("aa"));
    CHECK_FALSE(compilingNow.value(QStringLiteral("done")).toBool());
    CHECK(compilingNow.value(QStringLiteral("step")).toString() == QStringLiteral("compiling"));
    CHECK(compilingNow.value(QStringLiteral("index")).toInt() == 2);

    const auto cardShown = [](const QVariantMap& progress) {
        return !progress.value(QStringLiteral("step")).toString().isEmpty() &&
               !progress.value(QStringLiteral("done")).toBool();
    };
    CHECK_FALSE(cardShown(finished));
    CHECK(cardShown(started));
    CHECK(cardShown(compilingNow));
    CHECK(finished.value(QStringLiteral("index")).toInt() == finished.value(QStringLiteral("count")).toInt());
}

TEST_CASE("R12: debugging is offered only once the logic is open and a phone can run it, and never in a task window")
{
    CHECK_FALSE(debugReadyOf(false, false, false, false));
    CHECK_FALSE(debugReadyOf(true, false, false, false));
    CHECK_FALSE(debugReadyOf(false, true, false, false));
    CHECK(debugReadyOf(true, true, false, false));
    CHECK(debugReadyOf(true, false, false, true));
    CHECK(debugReadyOf(false, false, false, true));
    CHECK_FALSE(debugReadyOf(true, true, true, false));
    CHECK_FALSE(debugReadyOf(true, true, true, true));
}

TEST_CASE("R12: a syntax problem says its English words only in the details, and the sentence is the translated one")
{
    ScriptProblem syntax;
    syntax.code = QStringLiteral("GS0100");
    syntax.message = QStringLiteral("syntax error: expected ','");
    CHECK(gs::app::localizedCheckMessage(syntax) == QStringLiteral("Syntax error: expected ','"));

    ScriptProblem plain;
    plain.code = QStringLiteral("GS0100");
    plain.message = QStringLiteral("expected ')'");
    CHECK(gs::app::localizedCheckMessage(plain) == QStringLiteral("Syntax error: expected ')'"));

    ScriptProblem colon;
    colon.code = QStringLiteral("GS0100");
    colon.message = QStringLiteral("syntax error: expected ':'");
    CHECK(gs::app::localizedCheckMessage(colon) == QStringLiteral("Syntax error: expected ':'"));
}

TEST_CASE("R12: a compiler's own English words land in the details, not in the sentence shown")
{
    ScriptProblem syntax;
    syntax.code = QStringLiteral("GS0100");
    syntax.message = QStringLiteral("syntax error: expected ','");
    const QString sentence = gs::app::localizedCheckMessage(syntax);
    CHECK(sentence == QStringLiteral("Syntax error: expected ','"));
    CHECK_FALSE(sentence.startsWith(QStringLiteral("syntax error")));

    ScriptProblem compiler;
    compiler.code = QStringLiteral("GS-CHECK-012");
    compiler.arguments = {QStringLiteral("2"), QStringLiteral("tsc: unknown option")};
    compiler.message = QStringLiteral("the TypeScript compiler failed (exit code 2): tsc: unknown option");
    CHECK(gs::app::localizedCheckMessage(compiler).startsWith(
        QStringLiteral("The TypeScript compiler failed (exit code 2)")));
}

TEST_CASE("R12: a rule problem is worded from its template and keeps the compiler's own words as the detail")
{
    ScriptProblem rule;
    rule.code = QStringLiteral("bp.defaultActionNotFirst");
    rule.message = QStringLiteral("Default Action must come right after its event");
    rule.source = QStringLiteral("blueprint");
    rule.graph = QStringLiteral("g1");
    rule.node = QStringLiteral("n2");
    gs::app::localizeProblem(rule);
    CHECK(rule.message == QStringLiteral("Default Action must come right after its event"));
    CHECK(rule.detail.isEmpty());
    CHECK(rule.graph == QStringLiteral("g1"));
    CHECK(rule.node == QStringLiteral("n2"));

    ScriptProblem syntax;
    syntax.code = QStringLiteral("GS0100");
    syntax.message = QStringLiteral("syntax error: expected ','");
    gs::app::localizeProblem(syntax);
    CHECK(syntax.message == QStringLiteral("Syntax error: expected ','"));
    CHECK(syntax.detail == QStringLiteral("syntax error: expected ','"));

    ScriptProblem known;
    known.code = QStringLiteral("GS-CHECK-004");
    known.arguments = {QStringLiteral("library.ts")};
    known.message = QStringLiteral("the file cannot be read");
    gs::app::localizeProblem(known);
    CHECK(known.message == QStringLiteral("library.ts cannot be read"));
    CHECK(known.detail == QStringLiteral("the file cannot be read"));

    ScriptProblem untouched;
    untouched.code = QStringLiteral("TS2322");
    untouched.message = QStringLiteral("Type 'string' is not assignable to type 'number'.");
    gs::app::localizeProblem(untouched);
    CHECK(untouched.message == QStringLiteral("Type 'string' is not assignable to type 'number'."));
    CHECK(untouched.detail.isEmpty());

    ScriptProblem kept;
    kept.code = QStringLiteral("GS0100");
    kept.message = QStringLiteral("syntax error: expected '}'");
    kept.detail = QStringLiteral("already here");
    gs::app::localizeProblem(kept);
    CHECK(kept.detail == QStringLiteral("already here"));
}

TEST_CASE("R12: the migration offer is worked out only for a profile that still has old logic")
{
    gs::bp::MigrationState state;
    state.needed = false;
    gs::bp::MigrationOfferView offer;
    offer.needed = true;
    offer.written = {"logic.gsbp"};
    const MigrationOffer ignored = migrationOfferOf(state, offer);
    CHECK_FALSE(ignored.canMigrate);
    CHECK(ignored.written.isEmpty());
    CHECK(ignored.removed.isEmpty());
    CHECK(ignored.problem.isEmpty());

    gs::bp::MigrationState broken;
    broken.needed = true;
    broken.problem = "two files claim the same control";
    offer.written = {"logic.gsbp"};
    offer.removed = {"logic.ts"};
    const MigrationOffer refused = migrationOfferOf(broken, offer);
    CHECK_FALSE(refused.canMigrate);
    CHECK(refused.written.isEmpty());
    CHECK(refused.removed.isEmpty());

    gs::bp::MigrationState wanted;
    wanted.needed = true;
    const MigrationOffer shown = migrationOfferOf(wanted, offer);
    CHECK(shown.canMigrate);
    CHECK(shown.written == QStringList{QStringLiteral("logic.gsbp")});
    CHECK(shown.removed == QStringList{QStringLiteral("logic.ts")});
    CHECK(shown.problem.isEmpty());

    gs::bp::MigrationOfferView stuck;
    stuck.needed = true;
    stuck.problem = "a file cannot be written";
    const MigrationOffer why = migrationOfferOf(wanted, stuck);
    CHECK(why.canMigrate);
    CHECK_FALSE(why.problem.isEmpty());
}

TEST_CASE("R12: the stamp of a folder changes when a file in it changes")
{
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QString before = folderStamp(folder.path());
    REQUIRE_FALSE(before.isEmpty());
    CHECK(folderStamp(folder.path()) == before);

    const QString path = QDir(folder.path()).filePath(QStringLiteral("logic.gsbp"));
    QFile file(path);
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write("{}\n");
    file.close();
    const QString added = folderStamp(folder.path());
    CHECK(added != before);
    CHECK(folderStamp(folder.path()) == added);

    const QDateTime later = QDateTime::currentDateTime().addSecs(5);
    REQUIRE(file.open(QIODevice::ReadWrite));
    REQUIRE(file.setFileTime(later, QFileDevice::FileModificationTime));
    file.close();
    CHECK(folderStamp(folder.path()) != added);
}

TEST_CASE("R12: a recording with no operations says so rather than reporting a plain run to 0 ms")
{
    const QString empty = gs::app::replayNoteOf(0, true, QStringLiteral("aa 2026-11-27"), QStringLiteral("0"));
    CHECK(empty.contains(QStringLiteral("no operations")));
    CHECK_FALSE(empty.contains(QStringLiteral("0 ms")));

    const QString emptyFailed = gs::app::replayNoteOf(0, false, QStringLiteral("aa"), QStringLiteral("0"));
    CHECK(emptyFailed == QStringLiteral("The logic failed on aa; the console shows why"));
    CHECK_FALSE(emptyFailed.contains(QStringLiteral("no operations")));

    const QString ran = gs::app::replayNoteOf(12, true, QStringLiteral("aa"), QStringLiteral("1500"));
    CHECK(ran == QStringLiteral("Ran on aa up to 1500 ms"));

    const QString failed = gs::app::replayNoteOf(-1, false, QStringLiteral("aa"), QStringLiteral("0"));
    CHECK(failed == QStringLiteral("The logic failed on aa; the console shows why"));

    const QString unknown = gs::app::replayNoteOf(-1, true, QStringLiteral("aa"), QStringLiteral("250"));
    CHECK(unknown == QStringLiteral("Ran on aa up to 250 ms"));
}

TEST_CASE("R12: runtime lines the console shows come from templates, and the compiler's own English stays in the log")
{
    gs::script::Report loaded;
    loaded.kind = gs::script::ReportKind::ScriptLoaded;
    loaded.location.module = "logic.gsbp";
    CHECK(gs::app::consoleSummaryOf(loaded) == QStringLiteral("Loaded logic.gsbp"));

    gs::script::Report spike;
    spike.kind = gs::script::ReportKind::SliceSpike;
    spike.duration = std::chrono::milliseconds{24};
    spike.limit = std::chrono::milliseconds{8};
    CHECK(gs::app::consoleSummaryOf(spike) ==
          QStringLiteral("A task ran 24 ms without yielding (a warning above 8 ms)"));

    gs::script::Report stopped;
    stopped.kind = gs::script::ReportKind::TaskInterrupted;
    stopped.duration = std::chrono::milliseconds{700};
    stopped.limit = std::chrono::milliseconds{400};
    CHECK(gs::app::consoleSummaryOf(stopped) ==
          QStringLiteral("A task ran 700 ms without yielding and was stopped (limit 400 ms)"));

    gs::script::Report busy;
    busy.kind = gs::script::ReportKind::SustainedLoad;
    busy.duration = std::chrono::milliseconds{900};
    busy.window = std::chrono::milliseconds{2000};
    busy.limit = std::chrono::milliseconds{500};
    CHECK(gs::app::consoleSummaryOf(busy) ==
          QStringLiteral("Scripts were busy 900 ms of the last 2000 ms (a warning above 500 ms)"));

    gs::script::Report heavy;
    heavy.kind = gs::script::ReportKind::MemoryWarning;
    heavy.bytes = static_cast<std::size_t>(1536) * 1024 * 1024;
    heavy.byteLimit = static_cast<std::size_t>(1024) * 1024 * 1024;
    CHECK(gs::app::consoleSummaryOf(heavy) ==
          QStringLiteral("Scripts use 1536.0 MiB of memory (a warning above 1024.0 MiB)"));

    gs::script::Report reached;
    reached.kind = gs::script::ReportKind::MemoryLimit;
    reached.byteLimit = static_cast<std::size_t>(2048) * 1024 * 1024;
    CHECK(gs::app::consoleSummaryOf(reached) ==
          QStringLiteral("Scripts reached the 2048.0 MiB memory limit and were stopped"));

    gs::script::Report log;
    log.kind = gs::script::ReportKind::Log;
    log.message = "hello";
    CHECK(gs::app::consoleSummaryOf(log).isEmpty());

    gs::script::Report failed;
    failed.kind = gs::script::ReportKind::TaskFailed;
    failed.message = "boom";
    CHECK(gs::app::consoleSummaryOf(failed).isEmpty());
}

TEST_CASE("R11: a check message is chosen by its code and arguments, so other words for it change nothing")
{
    ScriptProblem file;
    file.code = QStringLiteral("GS-CHECK-004");
    file.arguments = {QStringLiteral("library.ts")};
    file.message = QStringLiteral("the file cannot be read");
    CHECK(gs::app::localizedCheckMessage(file).startsWith(QStringLiteral("library.ts cannot be read")));

    file.message = QStringLiteral("whatever words a later compiler writes here");
    CHECK(gs::app::localizedCheckMessage(file).startsWith(QStringLiteral("library.ts cannot be read")));

    ScriptProblem unknown;
    unknown.code = QStringLiteral("TS2322");
    unknown.message = QStringLiteral("anything");
    CHECK(gs::app::localizedCheckMessage(unknown) == QStringLiteral("anything"));

    ScriptProblem syntax;
    syntax.code = QStringLiteral("GS0100");
    syntax.message = QStringLiteral("expected ')'");
    CHECK(gs::app::localizedCheckMessage(syntax) == QStringLiteral("Syntax error: expected ')'"));

    ScriptProblem failed;
    failed.code = QStringLiteral("GS-CHECK-012");
    failed.arguments = {QStringLiteral("2"), QStringLiteral("tsc: unknown option")};
    failed.message = QStringLiteral("the TypeScript compiler failed (exit code 2): tsc: unknown option");
    CHECK(gs::app::localizedCheckMessage(failed).startsWith(
        QStringLiteral("The TypeScript compiler failed (exit code 2): tsc: unknown option")));

    ScriptProblem slow;
    slow.code = QStringLiteral("GS-CHECK-013");
    slow.arguments = {QStringLiteral("180")};
    slow.message = QStringLiteral("the TypeScript compiler did not finish within 180 seconds");
    CHECK(gs::app::localizedCheckMessage(slow).startsWith(
        QStringLiteral("The TypeScript compiler did not finish within 180 seconds")));

    ScriptProblem missing;
    missing.code = QStringLiteral("GS-CHECK-011");
    missing.message = QStringLiteral("the TypeScript compiler did not start");
    CHECK(gs::app::localizedCheckMessage(missing).startsWith(QStringLiteral("The TypeScript compiler did not start")));

    ScriptProblem rule;
    rule.code = QStringLiteral("GS-CHECK-101");
    rule.message = QStringLiteral("this loop never awaits, so it blocks the script until the watchdog stops it");
    CHECK(gs::app::localizedCheckMessage(rule).startsWith(QStringLiteral("This loop never awaits")));

    ScriptProblem profileFolder;
    profileFolder.code = QStringLiteral("GS-CHECK-006");
    CHECK(gs::app::localizedCheckMessage(profileFolder).startsWith(
        QStringLiteral("The profile folder has no logic.ts")));

    ScriptProblem project;
    project.code = QStringLiteral("GS-CHECK-014");
    CHECK(gs::app::localizedCheckMessage(project).startsWith(QStringLiteral("The project has no src/main.ts")));
}

TEST_CASE("R11: a broken profile or resources file says where the problem is, from its arguments")
{
    ScriptProblem profile;
    profile.code = QStringLiteral("GS-CHECK-005");
    profile.arguments = {QStringLiteral("$.controls[0].type"), QStringLiteral("must be a string")};
    profile.message = QStringLiteral("$.controls[0].type: must be a string");
    const QString profileText = gs::app::localizedCheckMessage(profile);
    CHECK(profileText.contains(QStringLiteral("$.controls[0].type")));
    CHECK(profileText.contains(QStringLiteral("must be a string")));
    CHECK_FALSE(profileText.startsWith(QStringLiteral("$.controls[0].type: must be a string")));

    ScriptProblem resources;
    resources.code = QStringLiteral("GS-CHECK-007");
    resources.arguments = {QStringLiteral("$.templates[0].file"),
                           QStringLiteral("must be the name of a .png file in res/, without folders")};
    resources.message = QStringLiteral("$.templates[0].file: must be the name of a .png file in res/, without folders");
    const QString resourcesText = gs::app::localizedCheckMessage(resources);
    CHECK(resourcesText.contains(QStringLiteral("$.templates[0].file")));
    CHECK(resourcesText.contains(QStringLiteral("must be the name of a .png file in res/, without folders")));

    ScriptProblem noParts;
    noParts.code = QStringLiteral("GS-CHECK-007");
    noParts.message = QStringLiteral("no colon here");
    CHECK(gs::app::localizedCheckMessage(noParts) == QStringLiteral("no colon here"));
}

TEST_CASE("R10: blueprint files are listed and opened like code")
{
    CHECK(fileKindOf(u"logic.gsbp") == ScriptFileKind::Blueprint);
    CHECK(fileKindOf(u"controls/fireMouseLeft.GSBP") == ScriptFileKind::Blueprint);
    CHECK(fileKindOf(u"library.blueprint.json") == ScriptFileKind::Text);
    CHECK(blueprintPath(u"task.gsbp"));
    CHECK_FALSE(blueprintPath(u"task.ts"));
    CHECK(shownInTree(u"logic.gsbp"));

    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    for (const char* name : {"profile.json", "logic.gsbp", "controls/fire.gsbp", "controls/fire.ts"}) {
        put(dir.filePath(QString::fromLatin1(name)), "x");
    }
    const std::vector<ScriptFile> files = scriptFiles(dir.path(), {});
    CHECK(fileAt(files, QStringLiteral("logic.gsbp")).kind == ScriptFileKind::Blueprint);
    CHECK(fileAt(files, QStringLiteral("controls/fire.gsbp")).kind == ScriptFileKind::Blueprint);
    CHECK(fileAt(files, QStringLiteral("controls/fire.ts")).kind == ScriptFileKind::Code);
}

TEST_CASE("R11: a folder too large for the tree says so instead of quietly listing a part of it")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    put(dir.filePath(QStringLiteral("logic.ts")), "x");
    for (int index = 0; index < 2100; ++index) {
        put(dir.filePath(QStringLiteral("res/frame%1.png").arg(index, 4, 10, QLatin1Char('0'))), "x");
    }
    const ScriptTree tree = scriptTree(dir.path(), {});
    CHECK(tree.files.size() == 2000);
    CHECK(tree.hiddenEntries > 0);
    CHECK(tree.deepFolders == 0);
    CHECK_FALSE(scriptFiles(dir.path(), {}).empty());

    QString deep = dir.filePath(QStringLiteral("deep"));
    for (int level = 0; level < 14; ++level) {
        deep += QStringLiteral("/d");
    }
    put(deep + QStringLiteral("/below.ts"), "x");
    const ScriptTree deepTree = scriptTree(dir.path(), {});
    CHECK(deepTree.deepFolders > 0);
}

TEST_CASE("R10: a folder's logic entry is its code or its blueprint, whichever it has")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    CHECK(logicEntryIn(dir.path()).isEmpty());

    put(dir.filePath(QStringLiteral("logic.gsbp")), "{}\n");
    CHECK(logicEntryIn(dir.path()) == QStringLiteral("logic.gsbp"));

    put(dir.filePath(QStringLiteral("logic.ts")), QStringLiteral("log.info(1);\n").toUtf8());
    CHECK(logicEntryIn(dir.path()) == QStringLiteral("logic.ts"));

    QTemporaryDir task;
    REQUIRE(task.isValid());
    put(task.filePath(QStringLiteral("task.gsbp")), "{}\n");
    CHECK(logicEntryIn(task.path()) == QStringLiteral("task.gsbp"));
    put(task.filePath(QStringLiteral("task.ts")), QStringLiteral("export default class A {}\n").toUtf8());
    CHECK(logicEntryIn(task.path()) == QStringLiteral("task.ts"));

    QTemporaryDir component;
    REQUIRE(component.isValid());
    put(component.filePath(QStringLiteral("component.gsbp")), "{}\n");
    CHECK(logicEntryIn(component.path()) == QStringLiteral("component.gsbp"));
}

TEST_CASE("R10: a profile whose only logic is in controls/<id>.gsbp still counts as having logic")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    CHECK_FALSE(controlBlueprintsIn(dir.path()));
    put(dir.filePath(QStringLiteral("controls/fire.ts")), QStringLiteral("x\n").toUtf8());
    CHECK_FALSE(controlBlueprintsIn(dir.path()));
    put(dir.filePath(QStringLiteral("controls/fire.gsbp")), QStringLiteral("{}\n").toUtf8());
    CHECK(controlBlueprintsIn(dir.path()));
}

TEST_CASE("R10: a blueprint starter is written in the file format the blueprint library reads back")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    put(dir.filePath(QStringLiteral("profile.json")),
        QByteArray(R"({"format":"gamescrcpy.profile","version":3,"meta":{"name":"Demo"},"controls":[]})"));

    const QString profile = blueprintStarter(gs::bp::AssetKind::Profile, dir.path(), QStringLiteral("logic.gsbp"));
    const gs::bp::ReadResult read = gs::bp::readAsset(profile.toStdString());
    REQUIRE(read.asset.has_value());
    CHECK(read.asset->kind == gs::bp::AssetKind::Profile);
    CHECK(profile.contains(QStringLiteral("gamescrcpy.blueprint")));

    const QString control = blueprintStarter(gs::bp::AssetKind::Control, dir.path(),
                                             QStringLiteral("controls/fire.gsbp"));
    const gs::bp::ReadResult controlRead = gs::bp::readAsset(control.toStdString());
    REQUIRE(controlRead.asset.has_value());
    CHECK(controlRead.asset->kind == gs::bp::AssetKind::Control);
    CHECK(controlRead.asset->control == "fire");

    const QString component = blueprintStarter(gs::bp::AssetKind::Component, dir.path(),
                                               QStringLiteral("component.gsbp"), QStringLiteral("builtin:hold"));
    const gs::bp::ReadResult componentRead = gs::bp::readAsset(component.toStdString());
    REQUIRE(componentRead.asset.has_value());
    CHECK(componentRead.asset->kind == gs::bp::AssetKind::Component);
    CHECK(componentRead.asset->component.base == "builtin:hold");
}

TEST_CASE("R10: inside an import clause the completion lists a blueprint's exported names")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    put(dir.filePath(QStringLiteral("library.gsbp")), QByteArrayLiteral(R"({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "library",
  "variables": [],
  "structs": [],
  "enums": [],
  "dispatchers": [
    { "id": "d1", "name": "bossFound", "public": true,
      "params": [ { "id": "q1", "name": "level", "type": "int" } ] }
  ],
  "graphs": [
    {
      "id": "f1",
      "kind": "function",
      "name": "combo",
      "public": true,
      "pure": false,
      "category": "",
      "description": "Sets off the combo",
      "inputs": [ { "id": "p1", "name": "times", "type": "int" } ],
      "outputs": [],
      "locals": [],
      "nodes": [
        { "id": "n1", "type": "function.entry", "x": 0, "y": 0, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "function.return", "x": 240, "y": 0, "data": {}, "values": {}, "comment": "" }
      ],
      "wires": [ { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] } ],
      "comments": []
    },
    {
      "id": "g1",
      "kind": "event",
      "name": "Events",
      "nodes": [
        { "id": "n9", "type": "event.custom", "x": 0, "y": 0,
          "data": { "name": "ping", "public": true,
                    "params": [ { "id": "q2", "name": "times", "type": "int" } ] },
          "values": {}, "comment": "" }
      ],
      "wires": [],
      "comments": []
    }
  ]
})"));
    const ImportSource imports{.folder = dir.path(), .document = QStringLiteral("logic.ts")};
    const QString line = QStringLiteral("import { co } from \"./library.gsbp\";");
    CHECK(importClauseAt(line, 11).inside);
    CHECK(importClauseAt(line, 11).specifier == QStringLiteral("./library.gsbp"));
    CHECK_FALSE(importClauseAt(line, 20).inside);
    CHECK_FALSE(importClauseAt(QStringLiteral("const x = 1;"), 5).inside);
    const std::vector<CompletionItem> items =
        completionsAt(fixtureApi(), fixtureNames(), line, 11, kScriptPlain, false, &imports);
    REQUIRE(items.size() == 1);
    CHECK(items.front().label == QStringLiteral("combo"));
    CHECK(items.front().detail == QStringLiteral("(times: number): void"));
    CHECK(items.front().documentation == QStringLiteral("Sets off the combo"));
    CHECK(items.front().insert == QStringLiteral("combo"));
    CHECK(items.front().from == 9);
    CHECK(items.front().caret == 5);

    const std::vector<CompletionItem> every = completionsAt(
        fixtureApi(), fixtureNames(), QStringLiteral("import {  } from \"./library.gsbp\";"), 10, kScriptPlain,
        false, &imports);
    REQUIRE(every.size() == 3);
    CHECK(every[0].label == QStringLiteral("bossFound"));
    CHECK(every[0].kind == QStringLiteral("variable"));
    CHECK(every[0].detail == QStringLiteral("((level: number) => void) & Dispatcher<[level: number]>"));
    CHECK(every[0].documentation.isEmpty());
    CHECK(every[0].insert == QStringLiteral("bossFound"));
    CHECK(every[1].label == QStringLiteral("combo"));
    CHECK(every[2].label == QStringLiteral("ping"));
    CHECK(every[2].kind == QStringLiteral("function"));
    CHECK(every[2].detail == QStringLiteral("(times: number): Promise<void>"));

    const std::vector<CompletionItem> missing = completionsAt(
        fixtureApi(), fixtureNames(), QStringLiteral("import { co } from \"./nothing.gsbp\";"), 11, kScriptPlain,
        false, &imports);
    CHECK(missing.empty());

    const std::vector<CompletionItem> plain =
        completionsAt(fixtureApi(), fixtureNames(), QStringLiteral("tou"), 3, kScriptPlain, false, &imports);
    CHECK(labelsOf(plain).contains(QStringLiteral("touch")));

    const std::vector<CompletionItem> component =
        completionsAt(fixtureApi(), fixtureNames(), QStringLiteral("import { de } from \"./fire.gsbp\";"), 11,
                      kScriptPlain, false, &imports);
    CHECK(component.empty());
}

namespace {

QStringList idsOf(const std::vector<NewFileEntry>& entries)
{
    QStringList ids;
    for (const NewFileEntry& entry : entries) {
        ids.append(entry.id);
    }
    return ids;
}

const NewFileEntry* entryWith(const std::vector<NewFileEntry>& entries, const QString& id)
{
    const auto found = std::ranges::find(entries, id, &NewFileEntry::id);
    return found != entries.end() ? &*found : nullptr;
}

}

TEST_CASE("R10: the new-file menu offers the blueprints this folder can make, and the component ones it can open")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const std::vector<ProfileName> controls{{.id = QStringLiteral("jump"), .detail = QStringLiteral("Jump · Tap")},
                                            {.id = QStringLiteral("fire-2"), .detail = QStringLiteral("Fire")}};

    const std::vector<NewFileEntry> profile = newFileEntries(dir.path(), controls, false, false);
    CHECK(idsOf(profile) ==
          QStringList{QStringLiteral("profile"), QStringLiteral("library"), QStringLiteral("control:jump"),
                      QStringLiteral("control:fire-2"), QStringLiteral("code"), QStringLiteral("file")});
    const NewFileEntry* const jump = entryWith(profile, QStringLiteral("control:jump"));
    REQUIRE(jump != nullptr);
    CHECK(jump->kind == QStringLiteral("blueprint"));
    CHECK(jump->blueprint == gs::bp::AssetKind::Control);
    CHECK(jump->path == QStringLiteral("controls/jump.gsbp"));
    CHECK(jump->title.contains(QStringLiteral("Jump · Tap")));
    const NewFileEntry* const profileEntry = entryWith(profile, QStringLiteral("profile"));
    REQUIRE(profileEntry != nullptr);
    CHECK(profileEntry->path == QStringLiteral("logic.gsbp"));
    CHECK(profileEntry->blueprint == gs::bp::AssetKind::Profile);

    put(dir.filePath(QStringLiteral("logic.gsbp")), "{}\n");
    put(dir.filePath(QStringLiteral("controls/jump.gsbp")), "{}\n");
    const std::vector<NewFileEntry> rest = newFileEntries(dir.path(), controls, false, false);
    CHECK(idsOf(rest) == QStringList{QStringLiteral("library"), QStringLiteral("control:jump"),
                                     QStringLiteral("control:fire-2"), QStringLiteral("code"),
                                     QStringLiteral("file")});
    const NewFileEntry* const kept = entryWith(rest, QStringLiteral("control:jump"));
    REQUIRE(kept != nullptr);
    CHECK(kept->path == QStringLiteral("controls/jump.gsbp"));
    CHECK(kept->existing);
    CHECK(kept->detail.contains(QStringLiteral("Already there")));
    const NewFileEntry* const fresh = entryWith(rest, QStringLiteral("control:fire-2"));
    REQUIRE(fresh != nullptr);
    CHECK_FALSE(fresh->existing);
    CHECK(fresh->detail == QStringLiteral("controls/fire-2.gsbp"));

    const std::vector<NewFileEntry> task = newFileEntries(dir.path(), {}, true, false);
    CHECK(idsOf(task) ==
          QStringList{QStringLiteral("task"), QStringLiteral("code"), QStringLiteral("file")});
    const NewFileEntry* const taskEntry = entryWith(task, QStringLiteral("task"));
    REQUIRE(taskEntry != nullptr);
    CHECK(taskEntry->blueprint == gs::bp::AssetKind::Task);

    const std::vector<NewFileEntry> component = newFileEntries(dir.path(), {}, false, true);
    CHECK(idsOf(component) ==
          QStringList{QStringLiteral("component"), QStringLiteral("code"), QStringLiteral("file")});
    const NewFileEntry* const componentEntry = entryWith(component, QStringLiteral("component"));
    REQUIRE(componentEntry != nullptr);
    CHECK(componentEntry->blueprint == gs::bp::AssetKind::Component);

    put(dir.filePath(QStringLiteral("task.gsbp")), "{}\n");
    CHECK(idsOf(newFileEntries(dir.path(), {}, true, false)) ==
          QStringList{QStringLiteral("code"), QStringLiteral("file")});
}

TEST_CASE("R12: a component blueprint that a profile already has is offered as an existing file, not as a new one")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const std::vector<ProfileName> controls{{.id = QStringLiteral("view"), .detail = QStringLiteral("View · Camera")},
                                            {.id = QStringLiteral("fire"), .detail = QStringLiteral("Fire")}};
    put(dir.filePath(QStringLiteral("controls/view.gsbp")), "{}\n");

    const std::vector<NewFileEntry> entries = newFileEntries(dir.path(), controls, false, false);
    const NewFileEntry* const view = entryWith(entries, QStringLiteral("control:view"));
    REQUIRE(view != nullptr);
    CHECK(view->existing);
    CHECK(view->detail.contains(QStringLiteral("Already there")));
    CHECK(view->detail.contains(QStringLiteral("controls/view.gsbp")));
    const NewFileEntry* const fire = entryWith(entries, QStringLiteral("control:fire"));
    REQUIRE(fire != nullptr);
    CHECK_FALSE(fire->existing);
    CHECK(fire->detail == QStringLiteral("controls/fire.gsbp"));
}

TEST_CASE("R10: each new-file menu entry writes the starter of its kind under its own path")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const std::vector<ProfileName> controls{{.id = QStringLiteral("jump"), .detail = QStringLiteral("Jump")}};
    for (const NewFileEntry& entry : newFileEntries(dir.path(), controls, false, false)) {
        if (entry.kind != QStringLiteral("blueprint")) {
            CHECK((entry.id == QStringLiteral("code") || entry.id == QStringLiteral("file")));
            CHECK(entry.path.isEmpty());
            continue;
        }
        const NewFileWrite wrote =
            writeNewFile(dir.path(), entry.path, blueprintStarter(entry.blueprint, dir.path(), entry.path));
        REQUIRE(wrote == NewFileWrite::Written);
        const gs::bp::ReadResult read = gs::bp::readAsset(contentsOf(dir.filePath(entry.path)).toStdString());
        REQUIRE(read.asset.has_value());
        CHECK(read.asset->kind == entry.blueprint);
        CHECK(writeNewFile(dir.path(), entry.path, QStringLiteral("second")) == NewFileWrite::Exists);
    }

    QTemporaryDir task;
    REQUIRE(task.isValid());
    const std::vector<NewFileEntry> taskEntries = newFileEntries(task.path(), {}, true, false);
    REQUIRE(!taskEntries.empty());
    CHECK(writeNewFile(task.path(), taskEntries.front().path,
                       blueprintStarter(taskEntries.front().blueprint, task.path(), taskEntries.front().path)) ==
          NewFileWrite::Written);
    const gs::bp::ReadResult taskRead =
        gs::bp::readAsset(contentsOf(task.filePath(taskEntries.front().path)).toStdString());
    REQUIRE(taskRead.asset.has_value());
    CHECK(taskRead.asset->kind == gs::bp::AssetKind::Task);

    QTemporaryDir component;
    REQUIRE(component.isValid());
    const std::vector<NewFileEntry> componentEntries = newFileEntries(component.path(), {}, false, true);
    REQUIRE(!componentEntries.empty());
    CHECK(writeNewFile(component.path(), componentEntries.front().path,
                       blueprintStarter(componentEntries.front().blueprint, component.path(),
                                        componentEntries.front().path, QStringLiteral("builtin:Hold"))) ==
          NewFileWrite::Written);
    const gs::bp::ReadResult componentRead =
        gs::bp::readAsset(contentsOf(component.filePath(componentEntries.front().path)).toStdString());
    REQUIRE(componentRead.asset.has_value());
    CHECK(componentRead.asset->kind == gs::bp::AssetKind::Component);
    CHECK(componentRead.asset->component.base == "builtin:Hold");
}

TEST_CASE("R12: a changed key file in the tree says so and counts the blocks it has over its default")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    put(dir.filePath(QStringLiteral("profile.json")), QByteArrayLiteral(
        R"({"format":"gamescrcpy.profile","version":3,"meta":{"name":"Demo"},"controls":[
            {"id":"fire","name":"Fire","type":"hold","inputs":{"press":"KeyF"}}]})"));
    const gs::input::LoadResult loaded =
        gs::input::loadProfile(contentsOf(dir.filePath(QStringLiteral("profile.json"))).toStdString());
    REQUIRE(loaded.ok());

    const QString path = writeKeyDefault(dir.path(), loaded.profile, QStringLiteral("fire"));
    CHECK(path == QStringLiteral("按键/F Fire.gsbp"));
    ScriptTree tree = scriptTree(dir.path(), {});
    markKeyFiles(tree, dir.path(), loaded.profile, {});
    const ScriptFile& untouched = fileAt(tree.files, path);
    CHECK(untouched.keyFile);
    CHECK(untouched.control == QStringLiteral("fire"));
    CHECK(untouched.keyDefault);
    CHECK(untouched.blocks == untouched.defaultBlocks);

    gs::bp::ReadResult read = gs::bp::readAsset(contentsOf(dir.filePath(path)).toStdString());
    REQUIRE(read.asset.has_value());
    gs::bp::Asset changed = *read.asset;
    gs::bp::Node extra;
    extra.id = "n99";
    extra.type = "flow.branch";
    extra.x = 40;
    extra.y = 400;
    extra.data = nlohmann::json::object();
    extra.values = nlohmann::json::object();
    extra.extra = nlohmann::json::object();
    changed.graphs.front().nodes.push_back(extra);
    put(dir.filePath(path), QByteArray::fromStdString(gs::bp::writeAsset(changed)));

    tree = scriptTree(dir.path(), {});
    markKeyFiles(tree, dir.path(), loaded.profile, {});
    const ScriptFile& edited = fileAt(tree.files, path);
    CHECK_FALSE(edited.keyDefault);
    CHECK(edited.blocks == edited.defaultBlocks + 1);
}

TEST_CASE("R12: a key file put back to its default is gone from the disk yet stays in the tree as the default")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    put(dir.filePath(QStringLiteral("profile.json")), QByteArrayLiteral(
        R"({"format":"gamescrcpy.profile","version":3,"meta":{"name":"Demo"},"controls":[
            {"id":"fire","name":"Fire","type":"hold","inputs":{"press":"KeyF"}}]})"));
    const gs::input::LoadResult loaded =
        gs::input::loadProfile(contentsOf(dir.filePath(QStringLiteral("profile.json"))).toStdString());
    REQUIRE(loaded.ok());
    const QString keyPath = writeKeyDefault(dir.path(), loaded.profile, QStringLiteral("fire"));
    REQUIRE(QFileInfo::exists(dir.filePath(keyPath)));

    CHECK(QFile::remove(dir.filePath(keyPath)));
    CHECK_FALSE(QFileInfo::exists(dir.filePath(keyPath)));

    ScriptTree tree = scriptTree(dir.path(), {});
    markKeyFiles(tree, dir.path(), loaded.profile, {});
    const ScriptFile& kept = fileAt(tree.files, keyPath);
    CHECK_FALSE(kept.onDisk);
    CHECK(kept.keyDefault);
    CHECK(kept.control == QStringLiteral("fire"));
}

TEST_CASE("R12: a component without a key file still shows its key in the tree, marked as its default")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    put(dir.filePath(QStringLiteral("profile.json")), QByteArrayLiteral(
        R"({"format":"gamescrcpy.profile","version":3,"meta":{"name":"Demo"},"controls":[
            {"id":"view","name":"Look","type":"camera","inputs":{"turnLeft":"MouseMove"}},
            {"id":"fire","name":"Fire","type":"hold","inputs":{"press":"KeyF"}}]})"));
    const gs::input::LoadResult loaded =
        gs::input::loadProfile(contentsOf(dir.filePath(QStringLiteral("profile.json"))).toStdString());
    REQUIRE(loaded.ok());
    const QString onDisk = writeKeyDefault(dir.path(), loaded.profile, QStringLiteral("fire"));
    CHECK(QFileInfo::exists(dir.filePath(onDisk)));

    ScriptTree tree = scriptTree(dir.path(), {});
    markKeyFiles(tree, dir.path(), loaded.profile, {});
    const std::vector<PendingKeyFile> pending = pendingKeyFiles(dir.path(), loaded.profile);
    REQUIRE(pending.size() == 1);
    CHECK(pending.front().control == QStringLiteral("view"));
    const ScriptFile& missing = fileAt(tree.files, pending.front().path);
    CHECK_FALSE(missing.onDisk);
    CHECK(missing.keyDefault);
    CHECK(missing.control == QStringLiteral("view"));
    CHECK(fileAt(tree.files, onDisk).onDisk);

    const ScriptFile& folder = fileAt(tree.files, QStringLiteral("按键"));
    CHECK(folder.folder);
    const qsizetype at = std::distance(tree.files.begin(),
                                       std::ranges::find(tree.files, missing.path, &ScriptFile::path));
    const qsizetype folderAt =
        std::distance(tree.files.begin(), std::ranges::find(tree.files, QStringLiteral("按键"), &ScriptFile::path));
    CHECK(at == folderAt + 1);
    CHECK(missing.depth == folder.depth + 1);
}

TEST_CASE("R12: a key file written before the control field existed still counts as its default in the tree")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    put(dir.filePath(QStringLiteral("profile.json")), QByteArrayLiteral(
        R"({"format":"gamescrcpy.profile","version":3,"meta":{"name":"Demo"},"controls":[
            {"id":"fire","name":"Fire","type":"hold","inputs":{"press":"KeyF"}}]})"));
    const gs::input::LoadResult loaded =
        gs::input::loadProfile(contentsOf(dir.filePath(QStringLiteral("profile.json"))).toStdString());
    REQUIRE(loaded.ok());
    const QString path = writeKeyDefault(dir.path(), loaded.profile, QStringLiteral("fire"));
    gs::bp::ReadResult read = gs::bp::readAsset(contentsOf(dir.filePath(path)).toStdString());
    REQUIRE(read.asset.has_value());
    gs::bp::Asset old = *read.asset;
    old.control.clear();
    put(dir.filePath(path), QByteArray::fromStdString(gs::bp::writeAsset(old)));

    ScriptTree tree = scriptTree(dir.path(), {});
    markKeyFiles(tree, dir.path(), loaded.profile, {});
    const ScriptFile& kept = fileAt(tree.files, path);
    CHECK(kept.keyFile);
    CHECK_FALSE(kept.unreadable);
    CHECK(kept.control == QStringLiteral("fire"));
    CHECK(kept.keyDefault);
    CHECK(kept.onDisk);
    CHECK(pendingKeyFiles(dir.path(), loaded.profile).empty());
    CHECK(std::ranges::count(tree.files, path, &ScriptFile::path) == 1);
}

TEST_CASE("R12: a key file that cannot be read says so instead of counting as changed")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    put(dir.filePath(QStringLiteral("profile.json")), QByteArrayLiteral(
        R"({"format":"gamescrcpy.profile","version":3,"meta":{"name":"Demo"},"controls":[
            {"id":"fire","name":"Fire","type":"hold","inputs":{"press":"KeyF"}}]})"));
    const gs::input::LoadResult loaded =
        gs::input::loadProfile(contentsOf(dir.filePath(QStringLiteral("profile.json"))).toStdString());
    REQUIRE(loaded.ok());
    const QString path = QStringLiteral("按键/F Fire.gsbp");
    put(dir.filePath(path), QByteArrayLiteral("this is not a blueprint\n"));

    ScriptTree tree = scriptTree(dir.path(), {});
    markKeyFiles(tree, dir.path(), loaded.profile, {});
    const ScriptFile& broken = fileAt(tree.files, path);
    CHECK(broken.keyFile);
    CHECK(broken.unreadable);
    CHECK_FALSE(broken.keyDefault);
    CHECK(broken.blocks == 0);
    CHECK(broken.control == QStringLiteral("fire"));
    CHECK(pendingKeyFiles(dir.path(), loaded.profile).empty());
}

TEST_CASE("R12: the key rows the profile editor asks for come from the same walk as the workbench file table")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    put(dir.filePath(QStringLiteral("profile.json")), QByteArrayLiteral(
        R"({"format":"gamescrcpy.profile","version":3,"meta":{"name":"Demo"},"controls":[
            {"id":"fire","name":"Fire","type":"hold","inputs":{"press":"KeyF"}},
            {"id":"view","name":"Look","type":"camera","inputs":{"turnLeft":"MouseMove"}}]})"));
    const gs::input::LoadResult loaded =
        gs::input::loadProfile(contentsOf(dir.filePath(QStringLiteral("profile.json"))).toStdString());
    REQUIRE(loaded.ok());
    const QString written = writeKeyDefault(dir.path(), loaded.profile, QStringLiteral("fire"));

    const std::vector<ScriptFile> rows = keyFileRows(dir.path(), loaded.profile);
    REQUIRE(rows.size() == 2);
    const ScriptFile& onDisk = fileAt(rows, written);
    CHECK(onDisk.control == QStringLiteral("fire"));
    CHECK(onDisk.keyDefault);
    CHECK(onDisk.onDisk);
    CHECK_FALSE(onDisk.unreadable);
    const auto missing = std::ranges::find(rows, QStringLiteral("view"), &ScriptFile::control);
    REQUIRE(missing != rows.end());
    CHECK(missing->path.startsWith(QStringLiteral("按键/")));
    CHECK(missing->path != written);
    CHECK(missing->keyDefault);
    CHECK_FALSE(missing->onDisk);
}

TEST_CASE("R12: the control a key default belongs to comes from the open document first, then from the file name, then from the disk")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    put(dir.filePath(QStringLiteral("profile.json")), QByteArrayLiteral(
        R"({"format":"gamescrcpy.profile","version":3,"meta":{"name":"Demo"},"controls":[
            {"id":"fire","name":"Fire","type":"hold","inputs":{"press":"KeyF"}},
            {"id":"jump","name":"Jump","type":"tap","inputs":{"press":"Space"}}]})"));
    const gs::input::LoadResult loaded =
        gs::input::loadProfile(contentsOf(dir.filePath(QStringLiteral("profile.json"))).toStdString());
    REQUIRE(loaded.ok());
    const QString path = QStringLiteral("按键/F Fire.gsbp");
    gs::bp::Context environment;
    environment.ownControl = "fire";
    CHECK(keyControlIn(dir.path(), path, QStringLiteral("jump"), loaded.profile, environment) ==
          QStringLiteral("fire"));

    environment.ownControl.clear();
    CHECK(keyControlIn(dir.path(), path, QStringLiteral("jump"), loaded.profile, environment) ==
          QStringLiteral("jump"));
    CHECK(keyControlIn(dir.path(), path, QString(), loaded.profile, environment) == QStringLiteral("fire"));
    CHECK(keyControlIn(dir.path(), QStringLiteral("按键/A B.gsbp"), QString(), loaded.profile, environment).isEmpty());

    gs::bp::Asset asset;
    asset.kind = gs::bp::AssetKind::Control;
    asset.control = "jump";
    put(dir.filePath(QStringLiteral("按键/A B.gsbp")), QByteArray::fromStdString(gs::bp::writeAsset(asset)));
    CHECK(keyControlIn(dir.path(), QStringLiteral("按键/A B.gsbp"), QString(), loaded.profile, environment) ==
          QStringLiteral("jump"));
}

TEST_CASE("R12: restoring a key default writes the component's own default and undo brings the old text back")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    put(dir.filePath(QStringLiteral("profile.json")), QByteArrayLiteral(
        R"({"format":"gamescrcpy.profile","version":3,"meta":{"name":"Demo"},"controls":[
            {"id":"fire","name":"Fire","type":"hold","inputs":{"press":"KeyF"}}]})"));
    const gs::input::LoadResult loaded =
        gs::input::loadProfile(contentsOf(dir.filePath(QStringLiteral("profile.json"))).toStdString());
    REQUIRE(loaded.ok());
    const QString path = QStringLiteral("按键/F Fire.gsbp");
    const QString edited = QStringLiteral(
        R"({"format":"gamescrcpy.blueprint","version":2,"kind":"control","control":"fire","graphs":[]})");
    REQUIRE(writeKeyDefault(dir.path(), loaded.profile, QStringLiteral("fire")) == path);
    const std::shared_ptr<const gs::bp::Context> environment = blueprintContext(dir.path(), path);
    REQUIRE(environment != nullptr);
    REQUIRE(environment->ownControl == "fire");

    const QString freshText = QString::fromUtf8(contentsOf(dir.filePath(path)));
    EditedText withEditor(edited);
    REQUIRE(replaceKeyDefault(withEditor, freshText));
    CHECK(withEditor.text() == freshText);
    const gs::bp::ReadResult read = gs::bp::readAsset(withEditor.text().toStdString());
    REQUIRE(read.asset.has_value());
    CHECK(gs::bp::isControlStarter(*read.asset, *environment));
    withEditor.editor()->undo();
    CHECK(withEditor.text() == edited);

    PlainText withoutEditor(edited);
    REQUIRE(replaceKeyDefault(withoutEditor, freshText));
    CHECK(withoutEditor.text() == freshText);
}

TEST_CASE("R12: a key file the profile already has is known as its default when opened from the disk")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    put(dir.filePath(QStringLiteral("profile.json")), QByteArrayLiteral(
        R"({"format":"gamescrcpy.profile","version":3,"meta":{"name":"Demo"},"controls":[
            {"id":"fire","name":"Fire","type":"hold","inputs":{"press":"KeyF"}}]})"));
    const gs::input::LoadResult loaded =
        gs::input::loadProfile(contentsOf(dir.filePath(QStringLiteral("profile.json"))).toStdString());
    REQUIRE(loaded.ok());
    const QString path = writeKeyDefault(dir.path(), loaded.profile, QStringLiteral("fire"));
    const std::shared_ptr<const gs::bp::Context> environment = blueprintContext(dir.path(), path);
    REQUIRE(environment != nullptr);
    const std::function<bool(const QString&)> test = defaultLogicTest(dir.path(), path, loaded.profile, *environment);
    REQUIRE(test);
    CHECK(test(QString::fromUtf8(contentsOf(dir.filePath(path)))));

    gs::bp::ReadResult read = gs::bp::readAsset(contentsOf(dir.filePath(path)).toStdString());
    REQUIRE(read.asset.has_value());
    gs::bp::Asset edited = *read.asset;
    edited.graphs.front().nodes.front().x += 40;
    CHECK_FALSE(test(QString::fromStdString(gs::bp::writeAsset(edited))));

    CHECK_FALSE(defaultLogicTest(dir.path(), QStringLiteral("controls/fire.gsbp"), loaded.profile, *environment));
    CHECK_FALSE(defaultLogicTest(dir.path(), QStringLiteral("logic.gsbp"), loaded.profile, *environment));
}

TEST_CASE("R10: a typed name keeps the extension it has; only a bare name becomes a code file")
{
    QString problem;
    CHECK(checkedFileName(QStringLiteral("notes"), problem) == QStringLiteral("notes.ts"));
    CHECK(checkedFileName(QStringLiteral("lib\\Tools"), problem) == QStringLiteral("lib/Tools.ts"));
    CHECK(checkedFileName(QStringLiteral("data.json"), problem) == QStringLiteral("data.json"));
    CHECK(checkedFileName(QStringLiteral("shared.mts"), problem) == QStringLiteral("shared.mts"));

    CHECK(checkedFileName(QStringLiteral("notes"), problem, FileNameMode::Any) == QStringLiteral("notes"));
    CHECK(checkedFileName(QStringLiteral("data.json"), problem, FileNameMode::Any) == QStringLiteral("data.json"));
    CHECK(checkedFileName(QStringLiteral("lib/Tools"), problem, FileNameMode::Any) == QStringLiteral("lib/Tools"));
    CHECK(checkedFileName(QStringLiteral("logic.gsbp"), problem, FileNameMode::Any) == QStringLiteral("logic.gsbp"));

    for (const char* refused : {"", "   ", "/abs", "../outside", "lib//x", "a:b", "what?", "dot.", ".hidden",
                                "types/x", "node_modules/x"}) {
        problem.clear();
        CHECK(checkedFileName(QString::fromLatin1(refused), problem, FileNameMode::Any).isEmpty());
        CHECK_FALSE(problem.isEmpty());
    }
}

TEST_CASE("R10: a typed .gsbp path gets the blueprint kind its place implies")
{
    CHECK(blueprintKindOfPath(u"logic.gsbp", false, false) == gs::bp::AssetKind::Profile);
    CHECK(blueprintKindOfPath(u"LogIc.GSBP", false, false) == gs::bp::AssetKind::Profile);
    CHECK(blueprintKindOfPath(u"library.gsbp", false, false) == gs::bp::AssetKind::Library);
    CHECK(blueprintKindOfPath(u"controls/fire.gsbp", false, false) == gs::bp::AssetKind::Control);
    CHECK(blueprintKindOfPath(u"task.gsbp", true, false) == gs::bp::AssetKind::Task);
    CHECK(blueprintKindOfPath(u"component.gsbp", false, true) == gs::bp::AssetKind::Component);
    CHECK(blueprintKindOfPath(u"task.gsbp", false, false) == gs::bp::AssetKind::Library);
    CHECK(blueprintKindOfPath(u"component.gsbp", false, false) == gs::bp::AssetKind::Library);
    CHECK(blueprintKindOfPath(u"sub/helpers.gsbp", false, false) == gs::bp::AssetKind::Library);
}

TEST_CASE("R10: a recording folder is one that has a session file in it")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    CHECK_FALSE(gs::app::recordingFolderReady(dir.path()));
    CHECK_FALSE(gs::app::recordingFolderReady(QString()));
    CHECK_FALSE(gs::app::recordingFolderReady(QStringLiteral(".")));
    CHECK_FALSE(gs::app::recordingFolderReady(QDir(dir.path()).filePath(QStringLiteral("missing"))));

    const QString folder = QDir(dir.path()).filePath(QStringLiteral("Demo 2026-11-23 04.50.35.gsrec"));
    REQUIRE(QDir().mkpath(folder));
    CHECK_FALSE(gs::app::recordingFolderReady(folder));
    put(QDir(folder).filePath(QStringLiteral("session.json")), "{}\n");
    CHECK(gs::app::recordingFolderReady(folder));
    CHECK(gs::app::recordingFolderReady(QDir::fromNativeSeparators(
        QDir(dir.path()).filePath(QStringLiteral("Demo 2026-11-23 04.50.35.gsrec")))));
    CHECK(gs::app::recordingFolderReady(folder + QLatin1Char('/')));
    CHECK_FALSE(gs::app::recordingFolderReady(QDir(folder).filePath(QStringLiteral("session.json"))));
}

TEST_CASE("R10: a name typed into the file field makes the file its extension says")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    QString problem;
    const QString blueprint = checkedFileName(QStringLiteral("logic.gsbp"), problem, FileNameMode::Any);
    CHECK(blueprint == QStringLiteral("logic.gsbp"));
    CHECK(writeNewFile(dir.path(), blueprint,
                       blueprintStarter(blueprintKindOfPath(blueprint, false, false), dir.path(), blueprint)) ==
          NewFileWrite::Written);
    const gs::bp::ReadResult read = gs::bp::readAsset(contentsOf(dir.filePath(blueprint)).toStdString());
    REQUIRE(read.asset.has_value());
    CHECK(read.asset->kind == gs::bp::AssetKind::Profile);
    CHECK(writeNewFile(dir.path(), blueprint, QString()) == NewFileWrite::Exists);

    const QString code = checkedFileName(QStringLiteral("notes"), problem);
    CHECK(code == QStringLiteral("notes.ts"));
    CHECK(writeNewFile(dir.path(), code, {}) == NewFileWrite::Written);
    CHECK(contentsOf(dir.filePath(code)).isEmpty());

    const QString data = checkedFileName(QStringLiteral("data.json"), problem);
    CHECK(data == QStringLiteral("data.json"));
    CHECK(writeNewFile(dir.path(), data, {}) == NewFileWrite::Written);
    CHECK(QFileInfo::exists(dir.filePath(QStringLiteral("data.json"))));
}

TEST_CASE("R10: the code file box refuses a .gsbp name instead of making a blueprint")
{
    QString problem;
    CHECK(checkedFileName(QStringLiteral("logic2.gsbp"), problem).isEmpty());
    CHECK_FALSE(problem.isEmpty());
    problem.clear();
    CHECK(checkedFileName(QStringLiteral("Library.GSBP"), problem).isEmpty());
    CHECK_FALSE(problem.isEmpty());
    problem.clear();
    CHECK(checkedFileName(QStringLiteral("notes"), problem) == QStringLiteral("notes.ts"));
    CHECK(problem.isEmpty());
    CHECK(checkedFileName(QStringLiteral("notes.gsbp.txt"), problem) == QStringLiteral("notes.gsbp.txt"));
}

TEST_CASE("R10: a file is renamed in its folder and keeps its extension")
{
    QString problem;
    CHECK(renamedFilePath(u"helper.ts", QStringLiteral("tools"), problem) == QStringLiteral("tools.ts"));
    CHECK(problem.isEmpty());
    CHECK(renamedFilePath(u"controls/fire.gsbp", QStringLiteral("jump"), problem) ==
          QStringLiteral("controls/jump.gsbp"));
    CHECK(problem.isEmpty());
    CHECK(renamedFilePath(u"data.json", QStringLiteral("  data2.json "), problem) == QStringLiteral("data2.json"));
    CHECK(renamedFilePath(u"notes.txt", QStringLiteral("a/b"), problem).isEmpty());
    CHECK_FALSE(problem.isEmpty());
    problem.clear();
    CHECK(renamedFilePath(u"helper.ts", QStringLiteral("helper.gsbp"), problem).isEmpty());
    CHECK_FALSE(problem.isEmpty());
    problem.clear();
    CHECK(renamedFilePath(u"library.gsbp", QStringLiteral("tools.ts"), problem).isEmpty());
    CHECK_FALSE(problem.isEmpty());
    problem.clear();
    CHECK(renamedFilePath(u"helper.ts", QStringLiteral(".hidden"), problem).isEmpty());
    CHECK_FALSE(problem.isEmpty());
    problem.clear();
    CHECK(renamedFilePath(u"helper.ts", QStringLiteral("   "), problem).isEmpty());
    CHECK_FALSE(problem.isEmpty());
    problem.clear();
    CHECK(renamedFilePath(u"library.ts", QStringLiteral("Library"), problem) == QStringLiteral("Library.ts"));
    CHECK(problem.isEmpty());
    CHECK(renamedFilePath(u"logic.ts.off", QStringLiteral("logic.ts"), problem) == QStringLiteral("logic.ts"));
    CHECK(problem.isEmpty());
    problem.clear();
    CHECK(renamedFilePath(u"helper.ts", QStringLiteral("helper."), problem).isEmpty());
    CHECK_FALSE(problem.isEmpty());
}

TEST_CASE("R12: a key file's control is read from its file, so a rename that changes it updates the page")
{
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QDir root(folder.path());
    REQUIRE(root.mkpath(QStringLiteral("按键")));
    const auto write = [&root](const QString& path, const QString& control) {
        QFile file(root.filePath(path));
        REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(QStringLiteral(R"({"format":"gamescrcpy.blueprint","version":2,"kind":"control","control":"%1",)"
                                  R"("graphs":[]})")
                       .arg(control)
                       .toUtf8());
    };
    write(QStringLiteral("按键/F 开火.gsbp"), QStringLiteral("fire"));
    write(QStringLiteral("按键/Space Jump.gsbp"), QStringLiteral("jump"));

    CHECK(keyControlOfFile(folder.path(), u"按键/F 开火.gsbp") == QStringLiteral("fire"));
    CHECK(keyControlOfFile(folder.path(), u"按键/Space Jump.gsbp") == QStringLiteral("jump"));
    CHECK(keyControlOfFile(folder.path(), u"按键/not here.gsbp").isEmpty());

    write(QStringLiteral("按键/F 开火.gsbp"), QStringLiteral("jump"));
    CHECK(keyControlOfFile(folder.path(), u"按键/F 开火.gsbp") == QStringLiteral("jump"));

    REQUIRE(root.mkpath(QStringLiteral("函数库")));
    write(QStringLiteral("函数库/aim.gsbp"), QStringLiteral("fire"));
    CHECK(keyControlOfFile(folder.path(), u"函数库/aim.gsbp").isEmpty());
    CHECK(keyControlOfFile(folder.path(), u"logic.gsbp").isEmpty());
}

TEST_CASE("R10: the code library starter makes a block and a latent block")
{
    const std::vector<gs::bp::External> made = gs::bp::codeLibraryFunctions(starterLibrary().toStdString());
    REQUIRE(made.size() == 2);
    CHECK(made[0].name == "greet");
    CHECK(made[0].file == "library.ts");
    CHECK(made[0].kind == gs::bp::ExternalKind::Function);
    CHECK(made[0].signature.description == "Greets a player by name");
    CHECK(made[0].signature.category == "My functions");
    CHECK_FALSE(made[0].signature.latent);
    REQUIRE(made[0].signature.inputs.size() == 1);
    CHECK(made[0].signature.inputs[0].name == "name");
    REQUIRE(made[0].signature.outputs.size() == 1);
    CHECK(made[0].signature.outputs[0].type == "text");
    CHECK(made[1].name == "greetLater");
    CHECK(made[1].signature.description == "Waits, then greets a player by name");
    CHECK(made[1].signature.category == "My functions");
    CHECK(made[1].signature.latent);
    REQUIRE(made[1].signature.inputs.size() == 2);
    CHECK(made[1].signature.inputs[1].name == "ms");
    REQUIRE(made[1].signature.outputs.size() == 1);
    CHECK(made[1].signature.outputs[0].type == "any");
}

TEST_CASE("R10: an exported symbol is found on the line that declares it")
{
    const QString text = QStringLiteral("const before = 1;\n"
                                        "export async function pick() {}\n"
                                        "export const aim = 1;\n"
                                        "export default class Wheel {}\n"
                                        "function hidden() {}\n"
                                        "export function wheel() {}\n");
    const SourcePlace pick = symbolPlace(text, QStringLiteral("pick"));
    CHECK(pick.line == 2);
    CHECK(pick.column == 23);
    const SourcePlace aim = symbolPlace(text, QStringLiteral("aim"));
    CHECK(aim.line == 3);
    CHECK(aim.column == 14);
    const SourcePlace wheel = symbolPlace(text, QStringLiteral("Wheel"));
    CHECK(wheel.line == 4);
    CHECK(wheel.column == 22);
    const SourcePlace hidden = symbolPlace(text, QStringLiteral("hidden"));
    CHECK(hidden.line == 1);
    CHECK(hidden.column == 1);
    CHECK(symbolPlace(text, QStringLiteral("absent")).line == 1);
    CHECK(symbolPlace(text, QString()).line == 1);
}

TEST_CASE("R12: the script editor lays every code line out at the line height it is handed")
{
    QTextDocument text;
    text.setPlainText("one\ntwo\nthree");
    applyEditorLineHeight(text, 26);
    for (QTextBlock block = text.begin(); block.isValid(); block = block.next()) {
        CHECK(block.blockFormat().lineHeight() == 26.0);
        CHECK(block.blockFormat().lineHeightType() == QTextBlockFormat::FixedHeight);
    }
    QTextCursor tail(&text);
    tail.movePosition(QTextCursor::End);
    tail.insertBlock();
    CHECK(tail.blockFormat().lineHeight() == 26.0);
    CHECK(tail.blockFormat().lineHeightType() == QTextBlockFormat::FixedHeight);
    text.setPlainText("four\nfive");
    for (QTextBlock block = text.begin(); block.isValid(); block = block.next()) {
        CHECK(block.blockFormat().lineHeight() == 0.0);
    }
    applyEditorLineHeight(text, 19);
    for (QTextBlock block = text.begin(); block.isValid(); block = block.next()) {
        CHECK(block.blockFormat().lineHeight() == 19.0);
        CHECK(block.blockFormat().lineHeightType() == QTextBlockFormat::FixedHeight);
    }
    text.setPlainText("six");
    applyEditorLineHeight(text, 0);
    for (QTextBlock block = text.begin(); block.isValid(); block = block.next())
        CHECK(block.blockFormat().lineHeight() == 0.0);
}

namespace {

QVariantMap sharedVariableSpec(const QString& name, const QString& value)
{
    return QVariantMap{{QStringLiteral("name"), name},
                       {QStringLiteral("kind"), QStringLiteral("int")},
                       {QStringLiteral("type"), QStringLiteral("int")},
                       {QStringLiteral("container"), QString()},
                       {QStringLiteral("keyKind"), QStringLiteral("text")},
                       {QStringLiteral("value"), value},
                       {QStringLiteral("scope"), QStringLiteral("file")},
                       {QStringLiteral("local"), false},
                       {QStringLiteral("inClass"), false},
                       {QStringLiteral("public"), false},
                       {QStringLiteral("page"), QString()}};
}

gs::bp::ReadResult readSharedVariables(const QString& file)
{
    QFile opened(file);
    if (!opened.open(QIODevice::ReadOnly)) {
        return {};
    }
    return gs::bp::readAsset(opened.readAll().toStdString());
}

}

TEST_CASE("R12: a global variable is written into the shared variables file, which is made when it is missing")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QString file = dir.filePath(QStringLiteral("全局/共享变量.gsbp"));
    REQUIRE_FALSE(QFileInfo::exists(file));

    const SharedVariableResult first = createSharedVariable(dir.path(), sharedVariableSpec("score", "0"));
    REQUIRE(first.write == SharedVariableWrite::Written);
    CHECK(first.path == QStringLiteral("全局/共享变量.gsbp"));
    CHECK(first.problem.isEmpty());
    REQUIRE(QFileInfo::exists(file));

    gs::bp::ReadResult read = readSharedVariables(file);
    REQUIRE(read.asset.has_value());
    CHECK(read.asset->scope == gs::bp::Scope::Global);
    REQUIRE(read.asset->variables.size() == 1);
    CHECK(read.asset->variables.front().name == "score");
    CHECK(read.asset->variables.front().type == "int");
    CHECK(read.asset->variables.front().isPublic);

    const SharedVariableResult second = createSharedVariable(dir.path(), sharedVariableSpec("level", "1"));
    REQUIRE(second.write == SharedVariableWrite::Written);
    read = readSharedVariables(file);
    REQUIRE(read.asset.has_value());
    REQUIRE(read.asset->variables.size() == 2);
    CHECK(read.asset->variables.at(0).name == "score");
    CHECK(read.asset->variables.at(1).name == "level");
}

TEST_CASE("R12: a global variable whose name the shared variables file already has is refused untouched")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QString file = dir.filePath(QStringLiteral("全局/共享变量.gsbp"));
    REQUIRE(createSharedVariable(dir.path(), sharedVariableSpec("score", "0")).write == SharedVariableWrite::Written);
    QFile before(file);
    REQUIRE(before.open(QIODevice::ReadOnly));
    const QByteArray bytes = before.readAll();
    before.close();

    const SharedVariableResult repeated = createSharedVariable(dir.path(), sharedVariableSpec("score", "5"));
    CHECK(repeated.write == SharedVariableWrite::Refused);
    CHECK_FALSE(repeated.problem.isEmpty());

    QFile after(file);
    REQUIRE(after.open(QIODevice::ReadOnly));
    CHECK(after.readAll() == bytes);
}

TEST_CASE("R12: a shared variables file that does not say it is global is refused")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QString file = dir.filePath(QStringLiteral("全局/共享变量.gsbp"));
    REQUIRE(QDir().mkpath(QFileInfo(file).absolutePath()));
    gs::bp::Asset local;
    local.kind = gs::bp::AssetKind::Profile;
    QFile raw(file);
    REQUIRE(raw.open(QIODevice::WriteOnly));
    raw.write(QByteArray::fromStdString(gs::bp::writeAsset(local)));
    raw.close();

    const SharedVariableResult result = createSharedVariable(dir.path(), sharedVariableSpec("score", "0"));
    CHECK(result.write == SharedVariableWrite::Refused);
    CHECK_FALSE(result.problem.isEmpty());
    const gs::bp::ReadResult read = readSharedVariables(file);
    REQUIRE(read.asset.has_value());
    CHECK(read.asset->scope == gs::bp::Scope::Local);
    CHECK(read.asset->variables.empty());
}
