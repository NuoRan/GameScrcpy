#include "ComponentLibrary.h"
#include "Declarations.h"
#include "Trash.h"
#include "UndoActions.h"

#include <gs/bp/Context.h>
#include <gs/script/ApiFiles.h>

#include <doctest/doctest.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTranslator>

#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using gs::app::chordForKey;
using gs::app::ComponentEntry;
using gs::app::ComponentLibrary;
using gs::app::componentPropsIn;
using gs::app::DeclaredSpec;

namespace {

std::filesystem::path pathOf(const QTemporaryDir& dir)
{
    return {dir.path().toStdWString()};
}

std::filesystem::path pathOf(const QString& text)
{
    return {text.toStdWString()};
}

std::filesystem::path examplesFolder()
{
    return pathOf(QString::fromUtf8(GS_EXAMPLE_COMPONENTS_DIR));
}

std::filesystem::path startersFolder()
{
    return pathOf(QString::fromUtf8(GS_COMPONENT_TEST_DATA_DIR));
}

void writeText(const std::filesystem::path& file, const std::string& text)
{
    std::filesystem::create_directories(file.parent_path());
    std::ofstream out(file, std::ios::binary);
    out << text;
}

std::string readLines(const std::filesystem::path& file)
{
    std::ifstream in(file, std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::string lines;
    for (const char c : text) {
        if (c != '\r') {
            lines += c;
        }
    }
    return lines;
}

class Application
{
public:
    Application()
    {
        if (QCoreApplication::instance() == nullptr) {
            m_app = std::make_unique<QCoreApplication>(m_argc, m_argv.data());
        }
    }

private:
    int m_argc = 1;
    char m_name[6] = "tests";
    std::array<char*, 2> m_argv{m_name, nullptr};
    std::unique_ptr<QCoreApplication> m_app;
};

class MarkingTranslator final : public QTranslator
{
public:
    explicit MarkingTranslator(QString prefix) : m_prefix(std::move(prefix))
    {
        QCoreApplication::installTranslator(this);
    }
    ~MarkingTranslator() override { QCoreApplication::removeTranslator(this); }

    [[nodiscard]] bool isEmpty() const override { return false; }

    [[nodiscard]] QString translate(const char* context, const char* sourceText, const char*, int) const override
    {
        if (std::string_view(context) != "ComponentLibrary") {
            return {};
        }
        return m_prefix + QString::fromUtf8(sourceText);
    }

private:
    QString m_prefix;
};

}

TEST_CASE("ADR-0091: a component's properties are read from static props without running the code")
{
    const std::vector<DeclaredSpec> props = componentPropsIn(QStringLiteral(R"(
export default class Combo extends Component {
    static props = {
        key: prop.key("q", { label: "Key" }),
        spare: prop.key(),
        target: prop.position(undefined, { label: "Target" }),
        times: prop.number(3, { min: 1, max: 9 }),
        word: prop.text("gg"),
        loop: prop.toggle(true),
        partner: prop.component("fire"),
        later: prop.later(1),
    };

    setup() {
        const local = { other: prop.number(5) };
    }
}
)"));
    REQUIRE(props.size() == 7);
    CHECK(props[0].name == QStringLiteral("key"));
    CHECK(props[0].kind == QStringLiteral("key"));
    CHECK(props[0].value.toString() == QStringLiteral("KeyQ"));
    CHECK(props[0].label == QStringLiteral("Key"));
    CHECK(props[1].kind == QStringLiteral("key"));
    CHECK_FALSE(props[1].value.isValid());
    CHECK(props[2].kind == QStringLiteral("position"));
    CHECK(props[2].label == QStringLiteral("Target"));
    CHECK(props[3].value.toDouble() == 3.0);
    REQUIRE(props[3].max.has_value());
    CHECK(*props[3].max == 9.0);
    CHECK(props[4].value.toString() == QStringLiteral("gg"));
    CHECK(props[5].value == QVariant(true));
    CHECK(props[6].kind == QStringLiteral("component"));
    CHECK(props[6].value.toString() == QStringLiteral("fire"));
    CHECK(componentPropsIn(QStringLiteral("export default class A extends Component {}")).empty());
}

TEST_CASE("ADR-0091: key names in static props are written as in profiles, the way the prelude reads them")
{
    CHECK(chordForKey(QStringLiteral("F")) == QStringLiteral("KeyF"));
    CHECK(chordForKey(QStringLiteral("f")) == QStringLiteral("KeyF"));
    CHECK(chordForKey(QStringLiteral("5")) == QStringLiteral("Digit5"));
    CHECK(chordForKey(QStringLiteral("Esc")) == QStringLiteral("Escape"));
    CHECK(chordForKey(QStringLiteral("Shift")) == QStringLiteral("ShiftLeft"));
    CHECK(chordForKey(QStringLiteral("WheelUp")) == QStringLiteral("Mouse.WheelUp"));
    CHECK(chordForKey(QStringLiteral("MouseLeft")) == QStringLiteral("Mouse.Left"));
    CHECK(chordForKey(QStringLiteral("GamepadA")) == QStringLiteral("Gamepad.A"));
    CHECK(chordForKey(QStringLiteral("KeyW")) == QStringLiteral("KeyW"));
    CHECK(chordForKey(QStringLiteral("Mouse.Right")) == QStringLiteral("Mouse.Right"));
}

TEST_CASE("ADR-0091: the example components are listed read-only with the properties they declare")
{
    QTemporaryDir mine;
    REQUIRE(mine.isValid());
    ComponentLibrary library(examplesFolder(), pathOf(mine));
    CHECK(library.examples().size() == 5);
    CHECK(library.mine().isEmpty());
    for (const char* id : {"double-tap", "burst", "in-turn", "toggle-hold"}) {
        INFO(id);
        const ComponentEntry* entry = library.find(QStringLiteral("examples/") + QString::fromLatin1(id));
        REQUIRE(entry != nullptr);
        CHECK(entry->example);
        CHECK_FALSE(entry->name.isEmpty());
        CHECK_FALSE(entry->description.isEmpty());
        REQUIRE_FALSE(entry->props.empty());
        CHECK(entry->props[0].kind == QStringLiteral("key"));
        CHECK(entry->props[0].value.toString() == QStringLiteral("KeyF"));
        CHECK(entry->blueprint);
        CHECK(QFile::exists(QDir(entry->folder).filePath(QStringLiteral("component.gsbp"))));
        CHECK_FALSE(QFile::exists(QDir(entry->folder).filePath(QStringLiteral("tsconfig.json"))));
    }
    const ComponentEntry* hints = library.find(QStringLiteral("examples/show-all-hints"));
    REQUIRE(hints != nullptr);
    CHECK(hints->blueprint);
    CHECK(QFile::exists(QDir(hints->folder).filePath(QStringLiteral("component.gsbp"))));
    CHECK_FALSE(QFile::exists(QDir(hints->folder).filePath(QStringLiteral("tsconfig.json"))));
    const ComponentEntry* burst = library.find(QStringLiteral("examples/burst"));
    CHECK(burst->name == QStringLiteral("Burst"));
    CHECK(burst->icon == QStringLiteral("zap"));
    REQUIRE(burst->props.size() == 3);
    CHECK(burst->props[1].name == QStringLiteral("times"));
    CHECK(burst->props[1].value.toDouble() == 3.0);
    const ComponentEntry* turn = library.find(QStringLiteral("examples/in-turn"));
    REQUIRE(turn->props.size() == 3);
    CHECK(turn->props[1].kind == QStringLiteral("position"));
    CHECK(turn->props[2].label == QStringLiteral("Third place"));
    CHECK_FALSE(library.setInfo(QStringLiteral("examples/burst"), QStringLiteral("name"), QStringLiteral("Mine")));
    CHECK_FALSE(library.remove(QStringLiteral("examples/burst")));
    CHECK(library.copyToMine(QStringLiteral("mine/none")).isEmpty());
    CHECK(library.info(QStringLiteral("mine/none")).isEmpty());
}

TEST_CASE("INP-012: the example that shows all key hints while held is listed read-only with one key that starts unbound")
{
    QTemporaryDir mine;
    REQUIRE(mine.isValid());
    ComponentLibrary library(examplesFolder(), pathOf(mine));
    const ComponentEntry* entry = library.find(QStringLiteral("examples/show-all-hints"));
    REQUIRE(entry != nullptr);
    CHECK(entry->example);
    CHECK(entry->name == QStringLiteral("Show all key hints while held"));
    CHECK(entry->description == QStringLiteral("Hold to see every key at full opacity"));
    CHECK(entry->icon == QStringLiteral("eye"));
    CHECK(entry->className == QStringLiteral("ShowAllHints"));
    CHECK(entry->type.isEmpty());
    CHECK(entry->parent.isEmpty());
    CHECK(entry->children.empty());
    REQUIRE(entry->props.size() == 1);
    CHECK(entry->props[0].name == QStringLiteral("key"));
    CHECK(entry->props[0].kind == QStringLiteral("key"));
    CHECK(entry->props[0].label == QStringLiteral("Key"));
    CHECK_FALSE(entry->props[0].value.isValid());
    CHECK(entry->blueprint);
    CHECK(QFile::exists(QDir(entry->folder).filePath(QStringLiteral("component.gsbp"))));
    CHECK_FALSE(QFile::exists(QDir(entry->folder).filePath(QStringLiteral("tsconfig.json"))));
    const QVariantMap shown = library.info(QStringLiteral("examples/show-all-hints"));
    CHECK(shown.value(QStringLiteral("example")).toBool());
    CHECK(shown.value(QStringLiteral("props")).toList().size() == 1);
    CHECK_FALSE(
        library.setInfo(QStringLiteral("examples/show-all-hints"), QStringLiteral("icon"), QStringLiteral("zap")));
}

TEST_CASE("ADR-0091: my components can be made, copied from an example and described, and are there after a restart")
{
    QTemporaryDir mine;
    REQUIRE(mine.isValid());
    QString first;
    {
        ComponentLibrary library(examplesFolder(), pathOf(mine));
        first = library.add(QStringLiteral("Combo!"));
        CHECK(first == QStringLiteral("mine/combo"));
        CHECK(library.add(QStringLiteral("Combo!")) == QStringLiteral("mine/combo-2"));
        REQUIRE(library.find(QStringLiteral("mine/combo-2")) != nullptr);
        CHECK(library.find(QStringLiteral("mine/combo-2"))->name == QStringLiteral("Combo! 2"));
        const ComponentEntry* made = library.find(first);
        REQUIRE(made != nullptr);
        CHECK_FALSE(made->example);
        CHECK(made->icon == QStringLiteral("sparkles"));
        REQUIRE(made->props.size() == 1);
        CHECK(made->props[0].name == QStringLiteral("key"));
        CHECK(made->props[0].value.toString() == QStringLiteral("KeyF"));
        const QDir folder(made->folder);
        CHECK(QFile::exists(folder.filePath(QStringLiteral("component.ts"))));
        CHECK(QFile::exists(folder.filePath(QStringLiteral("tsconfig.json"))));
        QFile info(folder.filePath(QStringLiteral("component.json")));
        REQUIRE(info.open(QIODevice::ReadOnly));
        const QJsonObject json = QJsonDocument::fromJson(info.readAll()).object();
        info.close();
        CHECK(json.value(QStringLiteral("format")).toString() == QStringLiteral("gamescrcpy.component"));
        CHECK(json.value(QStringLiteral("version")).toInt() == 1);
        CHECK(json.value(QStringLiteral("name")).toString() == QStringLiteral("Combo!"));

        const QString copy = library.copyToMine(QStringLiteral("examples/double-tap"));
        CHECK(copy == QStringLiteral("mine/double-tap-2"));
        REQUIRE(library.find(copy) != nullptr);
        CHECK(library.find(copy)->name == QStringLiteral("Double tap 2"));
        CHECK(library.find(copy)->props.size() == 2);
        CHECK(QFile::exists(QDir(library.find(copy)->folder).filePath(QStringLiteral("component.gsbp"))));
        CHECK_FALSE(QFile::exists(QDir(library.find(copy)->folder).filePath(QStringLiteral("tsconfig.json"))));
        CHECK(library.copyToMine(QStringLiteral("examples/double-tap")) == QStringLiteral("mine/double-tap-3"));
        CHECK(library.copyToMine(copy).isEmpty());
        CHECK(library.add(QStringLiteral("Burst")) == QStringLiteral("mine/burst-2"));
        CHECK(library.find(QStringLiteral("mine/burst-2"))->name == QStringLiteral("Burst 2"));

        CHECK(library.setInfo(first, QStringLiteral("icon"), QStringLiteral("zap")));
        CHECK_FALSE(library.setInfo(first, QStringLiteral("icon"), QStringLiteral("no-such-icon")));
        CHECK_FALSE(library.setInfo(first, QStringLiteral("name"), QStringLiteral("  ")));
        CHECK_FALSE(library.setInfo(first, QStringLiteral("colour"), QStringLiteral("red")));
        CHECK(library.setInfo(first, QStringLiteral("description"), QStringLiteral("Two keys in a row")));
        CHECK(library.setInfo(first, QStringLiteral("category"), QStringLiteral("Fight")));
        CHECK(library.mine().size() == 5);
    }
    ComponentLibrary reread(examplesFolder(), pathOf(mine));
    const ComponentEntry* again = reread.find(first);
    REQUIRE(again != nullptr);
    CHECK(again->name == QStringLiteral("Combo!"));
    CHECK(again->icon == QStringLiteral("zap"));
    CHECK(again->description == QStringLiteral("Two keys in a row"));
    CHECK(again->category == QStringLiteral("Fight"));
    CHECK_FALSE(reread.info(first).value(QStringLiteral("example")).toBool());
    CHECK(reread.mine().size() == 5);
}

TEST_CASE("ADR-0091: a bundled component is reused when its code is the same and kept as \"name 2\" when it differs")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path base = pathOf(root);
    ComponentLibrary library(base / "examples", base / "mine");
    const QString mine = library.add(QStringLiteral("Combo"));
    REQUIRE(library.find(mine) != nullptr);
    const std::filesystem::path made = pathOf(library.find(mine)->folder);

    const std::filesystem::path same = base / "bundle-same";
    std::filesystem::copy(made, same, std::filesystem::copy_options::recursive);
    CHECK(library.install(same) == mine);
    CHECK(library.mine().size() == 1);

    const std::filesystem::path other = base / "bundle-other";
    std::filesystem::copy(made, other, std::filesystem::copy_options::recursive);
    writeText(other / "component.ts", "export default class Other extends Component {}\n");
    const QString installed = library.install(other);
    CHECK(installed == QStringLiteral("mine/combo-2"));
    REQUIRE(library.find(installed) != nullptr);
    CHECK(library.find(installed)->name == QStringLiteral("Combo 2"));
    CHECK(library.find(mine)->name == QStringLiteral("Combo"));
    CHECK(library.install(base / "bundle-missing").isEmpty());

    QStringList saved;
    QObject::connect(&library, &ComponentLibrary::componentSaved, [&saved](const QString& ref) { saved.append(ref); });
    writeText(made / "component.ts", "export default class Changed extends Component {}\n");
    library.reload();
    CHECK(saved == QStringList{mine});
    CHECK(library.setInfo(mine, QStringLiteral("icon"), QStringLiteral("zap")));
    CHECK(saved == QStringList{mine});
}

TEST_CASE("R11: a components folder that cannot be listed keeps the components it had, and says why")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path base = pathOf(root);
    const std::filesystem::path mine = base / "mine";
    std::filesystem::create_directories(mine);
    ComponentLibrary library(base / "examples", mine);
    const QString made = library.add(QStringLiteral("Combo"));
    REQUIRE_FALSE(made.isEmpty());
    const qsizetype before = library.mine().size();
    CHECK(before > 0);
    CHECK(library.scanProblem().isEmpty());

    std::filesystem::remove_all(mine);
    std::ofstream(mine) << "not a folder";
    library.reload();
    CHECK(library.scanProblem().contains(QStringLiteral("cannot be read")));
    CHECK(library.mine().size() == before);
    CHECK(library.find(made) != nullptr);

    std::filesystem::remove(mine);
    std::filesystem::create_directories(mine);
    library.reload();
    CHECK(library.scanProblem().isEmpty());
    CHECK(library.mine().isEmpty());
}

TEST_CASE("ADR-0091: a component's base, inherited properties and children are read without running the code")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path base = pathOf(root);
    writeText(base / "mine" / "quick" / "component.ts", R"js(export default class Quick extends Hold {
    static props = { boost: prop.key("B"), press: prop.key("P"), times: prop.number(2) };
    cancel = this.child(Tap);

    onPressed() {}
}
)js");
    writeText(base / "mine" / "quicker" / "component.ts", R"js(import Quick from "../quick/component.ts";

export default class Quicker extends Quick {
    // it's quicker { than the base
    static props = {
        times: prop.number(5),
        word: prop.text("go"),
        target: prop.component(Skill),
        any: prop.component(),
        first: prop.component("jump"),
    };
    skills: Skill[] = [this.child(Skill), null, this.child(Skill)];
    label = "this.child(Hold)";
    static spare = 1;

    setup() {
        const local = this.child(Tap);
    }
}
)js");
    writeText(base / "mine" / "plain" / "component.ts", "export default class Plain extends Component {}\n");
    writeText(base / "mine" / "named" / "component.ts", "class Named extends Wasd {}\nexport default Named;\n");
    writeText(base / "mine" / "loop-a" / "component.ts",
              "import B from \"../loop-b/component.ts\";\nexport default class A extends B {}\n");
    writeText(base / "mine" / "loop-b" / "component.ts",
              "import A from \"../loop-a/component.ts\";\nexport default class B extends A {}\n");
    writeText(base / "mine" / "orphan" / "component.ts",
              "import Hold from \"../gone/component.ts\";\nexport default class Orphan extends Hold {}\n");
    ComponentLibrary library(base / "examples", base / "mine");

    const ComponentEntry* quick = library.find(QStringLiteral("mine/quick"));
    REQUIRE(quick != nullptr);
    CHECK(quick->type == QStringLiteral("hold"));
    CHECK(quick->parent.isEmpty());
    CHECK(quick->className == QStringLiteral("Quick"));
    REQUIRE(quick->props.size() == 2);
    CHECK(quick->props[0].name == QStringLiteral("boost"));
    CHECK(quick->props[1].name == QStringLiteral("times"));
    REQUIRE(quick->children.size() == 1);
    CHECK(quick->children[0].name == QStringLiteral("cancel"));
    CHECK(quick->children[0].type == QStringLiteral("tap"));

    const ComponentEntry* quicker = library.find(QStringLiteral("mine/quicker"));
    REQUIRE(quicker != nullptr);
    CHECK(quicker->type == QStringLiteral("hold"));
    CHECK(quicker->parent == QStringLiteral("mine/quick"));
    REQUIRE(quicker->props.size() == 6);
    CHECK(quicker->props[0].name == QStringLiteral("boost"));
    CHECK(quicker->props[1].name == QStringLiteral("times"));
    CHECK(quicker->props[1].value.toDouble() == 5.0);
    CHECK(quicker->props[2].name == QStringLiteral("word"));
    CHECK(quicker->props[3].of == QStringLiteral("skill"));
    CHECK_FALSE(quicker->props[3].value.isValid());
    CHECK(quicker->props[4].of.isEmpty());
    CHECK(quicker->props[5].value.toString() == QStringLiteral("jump"));
    REQUIRE(quicker->children.size() == 3);
    CHECK(quicker->children[0].name == QStringLiteral("cancel"));
    CHECK(quicker->children[1].name == QStringLiteral("skills.0"));
    CHECK(quicker->children[1].type == QStringLiteral("skill"));
    CHECK(quicker->children[2].name == QStringLiteral("skills.2"));

    CHECK(library.find(QStringLiteral("mine/plain"))->type.isEmpty());
    CHECK(library.find(QStringLiteral("mine/named"))->type == QStringLiteral("wasd"));
    CHECK(library.find(QStringLiteral("mine/named"))->className == QStringLiteral("Named"));
    CHECK(library.find(QStringLiteral("mine/loop-a"))->type.isEmpty());
    CHECK(library.find(QStringLiteral("mine/orphan"))->type.isEmpty());
    CHECK(library.find(QStringLiteral("mine/orphan"))->parent == QStringLiteral("mine/gone"));
    CHECK(library.extends(QStringLiteral("mine/quicker"), QStringLiteral("mine/quick")));
    CHECK(library.extends(QStringLiteral("mine/quick"), QStringLiteral("mine/quick")));
    CHECK_FALSE(library.extends(QStringLiteral("mine/quick"), QStringLiteral("mine/quicker")));
    CHECK_FALSE(library.extends(QStringLiteral("mine/loop-a"), QStringLiteral("mine/plain")));
    CHECK(library.info(QStringLiteral("mine/quicker")).value(QStringLiteral("type")).toString() == QStringLiteral("hold"));
}

TEST_CASE("ADR-0091: a new component starts from scratch, from a built-in component or from one of mine")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path base = pathOf(root);
    ComponentLibrary library(base / "examples", base / "mine");
    const auto starter = [&library](const QString& ref) {
        REQUIRE(library.find(ref) != nullptr);
        return readLines(pathOf(library.find(ref)->folder) / "component.ts");
    };

    const QString hold = library.add(QStringLiteral("Quick hold"), QStringLiteral("hold"));
    REQUIRE(hold == QStringLiteral("mine/quick-hold"));
    CHECK(starter(hold) == readLines(startersFolder() / "quick-hold" / "component.ts"));
    CHECK(library.find(hold)->type == QStringLiteral("hold"));
    CHECK(readLines(pathOf(library.find(hold)->folder) / "tsconfig.json") == gs::script::profileTsconfig());

    const QString jump = library.add(QStringLiteral("Jump"), QStringLiteral("tap"));
    CHECK(starter(jump) == readLines(startersFolder() / "jump" / "component.ts"));

    const QString combo = library.add(QStringLiteral("Combo"));
    CHECK(starter(combo) == readLines(startersFolder() / "combo" / "component.ts"));

    const QString plus = library.add(QStringLiteral("Quick hold plus"), hold);
    REQUIRE(plus == QStringLiteral("mine/quick-hold-plus"));
    CHECK(starter(plus) == readLines(startersFolder() / "quick-hold-plus" / "component.ts"));
    CHECK(library.find(plus)->parent == hold);
    CHECK(library.find(plus)->type == QStringLiteral("hold"));

    const QString comboPlus = library.add(QStringLiteral("Combo plus"), combo);
    CHECK(starter(comboPlus) == readLines(startersFolder() / "combo-plus" / "component.ts"));
    CHECK(library.find(comboPlus)->type.isEmpty());
    REQUIRE(library.find(comboPlus)->props.size() == 1);
    CHECK(library.find(comboPlus)->props[0].name == QStringLiteral("key"));

    const QString camera = library.add(QStringLiteral("Hold"), QStringLiteral("camera"));
    CHECK(starter(camera).starts_with("export default class MyHold extends Camera {\n    onTurnStart() {\n"));
    CHECK(library.add(QStringLiteral("Nope"), QStringLiteral("lever")).isEmpty());
    CHECK(library.add(QStringLiteral("Nope"), QStringLiteral("mine/none")).isEmpty());
    CHECK(library.mine().size() == 6);
}

TEST_CASE("ADR-0091: the starter components that come with the tests are read as they are written")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    ComponentLibrary library(pathOf(root) / "examples", startersFolder());
    const ComponentEntry* volley = library.find(QStringLiteral("mine/volley"));
    REQUIRE(volley != nullptr);
    CHECK(volley->type.isEmpty());
    REQUIRE(volley->children.size() == 3);
    CHECK(volley->children[0].name == QStringLiteral("cancel"));
    CHECK(volley->children[2].name == QStringLiteral("skills.1"));
    CHECK(volley->children[2].type == QStringLiteral("skill"));
    REQUIRE(volley->props.size() == 2);
    CHECK(volley->props[1].of == QStringLiteral("skill"));
    CHECK(library.find(QStringLiteral("mine/quick-hold-plus"))->parent == QStringLiteral("mine/quick-hold"));
    CHECK(library.find(QStringLiteral("mine/quick-hold-plus"))->type == QStringLiteral("hold"));
    CHECK(library.find(QStringLiteral("mine/jump"))->type == QStringLiteral("tap"));
}

TEST_CASE("R10: a component made with a blueprint is a folder with component.gsbp, read without running it")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    ComponentLibrary library(pathOf(root) / "examples", pathOf(root) / "mine");

    const QString made = library.add(QStringLiteral("Hold blueprint"), QStringLiteral("hold"), QStringLiteral("blueprint"));
    REQUIRE_FALSE(made.isEmpty());
    const ComponentEntry* entry = library.find(made);
    REQUIRE(entry != nullptr);
    CHECK(entry->blueprint);
    CHECK(entry->type == QStringLiteral("hold"));
    CHECK(QFile::exists(QDir(entry->folder).filePath(QStringLiteral("component.gsbp"))));
    CHECK_FALSE(QFile::exists(QDir(entry->folder).filePath(QStringLiteral("component.ts"))));
    CHECK(ComponentLibrary::entryIn(entry->folder) == QStringLiteral("component.gsbp"));

    const QString code = library.add(QStringLiteral("Hold code"), QStringLiteral("hold"));
    REQUIRE_FALSE(code.isEmpty());
    CHECK_FALSE(library.find(code)->blueprint);
    CHECK(QFile::exists(QDir(library.find(code)->folder).filePath(QStringLiteral("component.ts"))));

    const QString derived = library.add(QStringLiteral("Derived blueprint"), made, QStringLiteral("blueprint"));
    REQUIRE_FALSE(derived.isEmpty());
    CHECK(library.find(derived)->blueprint);
    CHECK(library.find(derived)->parent == made);
    CHECK(library.find(derived)->type == QStringLiteral("hold"));
    QFile derivedFile(QDir(library.find(derived)->folder).filePath(QStringLiteral("component.gsbp")));
    REQUIRE(derivedFile.open(QIODevice::ReadOnly));
    const QJsonObject derivedJson = QJsonDocument::fromJson(derivedFile.readAll()).object();
    derivedFile.close();
    CHECK(derivedJson.value(QStringLiteral("component")).toObject().value(QStringLiteral("base")).toString()
          == QStringLiteral("component:") + made);

    ComponentLibrary reread(pathOf(root) / "examples", pathOf(root) / "mine");
    CHECK(reread.find(made)->blueprint);
    CHECK(reread.find(made)->type == QStringLiteral("hold"));
    CHECK_FALSE(reread.find(code)->blueprint);
    CHECK(reread.find(derived)->parent == made);
    CHECK(reread.mine().size() == 3);
}

TEST_CASE("R10: a new component says its name and icon in its blueprint file too")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    ComponentLibrary library(pathOf(root) / "examples", pathOf(root) / "mine");
    const QString made = library.add(QStringLiteral("my-sample"), {}, QStringLiteral("blueprint"));
    REQUIRE_FALSE(made.isEmpty());
    const ComponentEntry* entry = library.find(made);
    REQUIRE(entry != nullptr);
    const QString folder = entry->folder;

    const auto infoOf = [folder](const QString& file) {
        QFile handle(QDir(folder).filePath(file));
        REQUIRE(handle.open(QIODevice::ReadOnly));
        return QJsonDocument::fromJson(handle.readAll()).object();
    };
    const QJsonObject info = infoOf(QStringLiteral("component.json"));
    CHECK(info.value(QStringLiteral("name")).toString() == QStringLiteral("my-sample"));
    QJsonObject component = infoOf(QStringLiteral("component.gsbp")).value(QStringLiteral("component")).toObject();
    CHECK(component.value(QStringLiteral("name")).toString() == info.value(QStringLiteral("name")).toString());
    CHECK(component.value(QStringLiteral("icon")).toString() == info.value(QStringLiteral("icon")).toString());

    CHECK(library.setInfo(made, QStringLiteral("name"), QStringLiteral("Renamed")));
    CHECK(library.setInfo(made, QStringLiteral("icon"), QStringLiteral("target")));
    component = infoOf(QStringLiteral("component.gsbp")).value(QStringLiteral("component")).toObject();
    CHECK(component.value(QStringLiteral("name")).toString() == QStringLiteral("Renamed"));
    CHECK(component.value(QStringLiteral("icon")).toString() == QStringLiteral("target"));
}

TEST_CASE("R10: a blueprint component's settings are its editable variables without running anything"){
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path folder = pathOf(root) / "mine" / "aim";
    writeText(folder / "component.gsbp", R"({"format":"gamescrcpy.blueprint","version":1,"kind":"component",
        "component":{"name":"开镜","description":"按住开镜","icon":"target","category":"","base":"builtin:hold"},
        "variables":[{"id":"v1","name":"按住多久","type":"duration","default":150,"category":"","description":"",
                      "keep":false,"editable":true,"public":true},
                     {"id":"v2","name":"提示","type":"text","default":"开镜","category":"","description":"",
                      "keep":false,"editable":true,"public":false},
                     {"id":"v3","name":"内部","type":"int","default":1,"category":"","description":"",
                      "keep":false,"editable":false,"public":false}],
        "graphs":[]})");

    ComponentLibrary library(pathOf(root) / "examples", pathOf(root) / "mine");
    const ComponentEntry* entry = library.find(QStringLiteral("mine/aim"));
    REQUIRE(entry != nullptr);
    CHECK(entry->blueprint);
    CHECK(entry->name == QString::fromUtf8("开镜"));
    CHECK(entry->description == QString::fromUtf8("按住开镜"));
    CHECK(entry->icon == QStringLiteral("target"));
    CHECK(entry->type == QStringLiteral("hold"));
    REQUIRE(entry->props.size() == 2);
    CHECK(entry->props[0].name == QString::fromUtf8("按住多久"));
    CHECK(entry->props[0].kind == QStringLiteral("number"));
    CHECK(entry->props[0].value.toDouble() == 150.0);
    CHECK(entry->props[1].kind == QStringLiteral("text"));
    CHECK(entry->props[1].value.toString() == QString::fromUtf8("开镜"));
}
TEST_CASE("R10: copying a blueprint component rewrites its base and a code child imports its parent's entry")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path base = pathOf(root);
    writeText(base / "examples" / "parent" / "component.gsbp", R"({"format":"gamescrcpy.blueprint","version":1,
        "kind":"component",
        "component":{"name":"Parent","description":"","icon":"pin","category":"","base":"builtin:Component"},
        "variables":[],"graphs":[]})");
    writeText(base / "examples" / "child" / "component.gsbp", R"({"format":"gamescrcpy.blueprint","version":1,
        "kind":"component",
        "component":{"name":"Child","description":"","icon":"pin","category":"","base":"component:examples/parent"},
        "variables":[],"graphs":[]})");
    ComponentLibrary library(base / "examples", base / "mine");
    const ComponentEntry* example = library.find(QStringLiteral("examples/child"));
    REQUIRE(example != nullptr);
    CHECK(example->parent == QStringLiteral("examples/parent"));

    const auto baseOf = [](const ComponentEntry& entry) {
        QFile file(QDir(entry.folder).filePath(QStringLiteral("component.gsbp")));
        if (!file.open(QIODevice::ReadOnly)) {
            return QString();
        }
        const QJsonObject json = QJsonDocument::fromJson(file.readAll()).object();
        return json.value(QStringLiteral("component")).toObject().value(QStringLiteral("base")).toString();
    };

    const QString copy = library.copyToMine(QStringLiteral("examples/child"));
    REQUIRE(copy == QStringLiteral("mine/child-2"));
    REQUIRE(library.find(copy) != nullptr);
    CHECK(library.find(copy)->parent == QStringLiteral("mine/parent-2"));
    CHECK(baseOf(*library.find(copy)) == QStringLiteral("component:mine/parent-2"));

    const QString again = library.copyToMine(QStringLiteral("examples/child"));
    REQUIRE(again == QStringLiteral("mine/child-3"));
    REQUIRE(library.find(again) != nullptr);
    CHECK(library.find(again)->parent == QStringLiteral("mine/parent-3"));
    CHECK(baseOf(*library.find(again)) == QStringLiteral("component:mine/parent-3"));

    const QString codeChild = library.add(QStringLiteral("Child code"), copy);
    REQUIRE_FALSE(codeChild.isEmpty());
    const std::string text = readLines(pathOf(library.find(codeChild)->folder) / "component.ts");
    CHECK(text.starts_with("import Child from \"../child-2/component.gsbp\";"));

    const QString blueprintChild = library.add(QStringLiteral("Child blueprint"), copy, QStringLiteral("blueprint"));
    REQUIRE_FALSE(blueprintChild.isEmpty());
    CHECK(library.find(blueprintChild)->blueprint);
    CHECK(baseOf(*library.find(blueprintChild)) == QStringLiteral("component:") + copy);
    CHECK(library.find(blueprintChild)->parent == copy);
}

TEST_CASE("R10: a placed component's control information carries the settings of its component")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    writeText(pathOf(root) / "mine" / "aim" / "component.gsbp", R"({"format":"gamescrcpy.blueprint","version":1,
        "kind":"component",
        "component":{"name":"Aim","description":"","icon":"target","category":"","base":"builtin:none"},
        "variables":[{"id":"v1","name":"holdMs","type":"duration","default":150,"category":"","description":"",
                      "keep":false,"editable":true,"public":false,"label":"Hold time"},
                     {"id":"v2","name":"loud","type":"bool","default":false,"category":"","description":"",
                      "keep":false,"editable":true,"public":false},
                     {"id":"v3","name":"inside","type":"int","default":1,"category":"","description":"",
                      "keep":false,"editable":false,"public":false}],
        "graphs":[]})");
    ComponentLibrary library(pathOf(root) / "examples", pathOf(root) / "mine");
    const auto context = std::make_shared<gs::bp::Context>();
    context->controls.push_back({.id = "aim",
                                 .name = "Aim",
                                 .type = "Component",
                                 .key = {},
                                 .component = "mine/aim",
                                 .settings = {}});
    context->controls.push_back({.id = "plain", .name = "Plain", .type = "Tap", .key = "F"});
    library.refineComponentContext(*context);
    REQUIRE(context->controls.size() == 2);
    REQUIRE(context->controls[0].settings.size() == 2);
    CHECK(context->controls[0].settings[0].name == "holdMs");
    CHECK(context->controls[0].settings[0].kind == "number");
    CHECK(context->controls[0].settings[0].label == "Hold time");
    CHECK(context->controls[0].settings[1].name == "loud");
    CHECK(context->controls[0].settings[1].kind == "toggle");
    CHECK(context->controls[0].settings[1].label == "loud");
    CHECK(context->controls[1].settings.empty());
}

TEST_CASE("R12: copying an example component writes the name and description it shows into the one file it reads from")
{
    QTemporaryDir mine;
    REQUIRE(mine.isValid());
    ComponentLibrary library(examplesFolder(), pathOf(mine));
    const ComponentEntry* source = library.find(QStringLiteral("examples/toggle-hold"));
    REQUIRE(source != nullptr);
    REQUIRE(source->blueprint);
    const QString sourceDescription = source->description;
    const QString sourceClass = source->className;
    REQUIRE_FALSE(sourceClass.isEmpty());

    const QString copy = library.copyToMine(QStringLiteral("examples/toggle-hold"));
    REQUIRE(copy == QStringLiteral("mine/toggle-hold-2"));
    const ComponentEntry* made = library.find(copy);
    REQUIRE(made != nullptr);
    CHECK(made->name == QStringLiteral("Toggle hold 2"));
    CHECK(made->description == sourceDescription);

    QFile file(QDir(made->folder).filePath(QStringLiteral("component.gsbp")));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject component =
        QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("component")).toObject();
    file.close();
    CHECK(component.value(QStringLiteral("description")).toString() == made->description);
    CHECK(component.value(QStringLiteral("name")).toString() == sourceClass);
    CHECK(component.value(QStringLiteral("label")).toString() == made->name);
    CHECK(made->className == sourceClass);

    const ComponentLibrary reread(examplesFolder(), pathOf(mine));
    const ComponentEntry* again = reread.find(copy);
    REQUIRE(again != nullptr);
    CHECK(again->name == made->name);
    CHECK(again->description == made->description);
}

TEST_CASE("R12: changing a blueprint component's name and description writes them where the library reads them")
{
    QTemporaryDir mine;
    REQUIRE(mine.isValid());
    ComponentLibrary library(examplesFolder(), pathOf(mine));
    const QString made = library.add(QStringLiteral("Sample"), {}, QStringLiteral("blueprint"));
    REQUIRE_FALSE(made.isEmpty());
    REQUIRE(library.setInfo(made, QStringLiteral("name"), QStringLiteral("Renamed")));
    REQUIRE(library.setInfo(made, QStringLiteral("description"), QStringLiteral("Says so")));
    CHECK(library.find(made)->name == QStringLiteral("Renamed"));
    CHECK(library.find(made)->description == QStringLiteral("Says so"));

    const ComponentLibrary reread(examplesFolder(), pathOf(mine));
    const ComponentEntry* again = reread.find(made);
    REQUIRE(again != nullptr);
    CHECK(again->name == QStringLiteral("Renamed"));
    CHECK(again->description == QStringLiteral("Says so"));
}

TEST_CASE("R12: a deleted component goes to the program's trash and comes back to the component library")
{
    std::unique_ptr<QCoreApplication> application;
    if (QCoreApplication::instance() == nullptr) {
        static int argc = 1;
        static char name[] = "test";
        static char* argv[] = {name, nullptr};
        application = std::make_unique<QCoreApplication>(argc, argv);
    }
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path mine = pathOf(root) / "mine";
    ComponentLibrary library(examplesFolder(), mine);
    const QString made = library.add(QStringLiteral("Remove me"), {}, QStringLiteral("blueprint"));
    REQUIRE_FALSE(made.isEmpty());
    const QString folder = library.find(made)->folder;

    gs::app::UndoActions undo;
    gs::app::Trash trash(pathOf(root) / "trash", gs::app::Trash::kDefaultKeepDays, &undo);
    library.setKeep([&trash](const QString& path, const QString& name, const QString& owner) {
        return trash.keep(path, QStringLiteral("component"), name, owner).problem;
    });

    QStringList removed;
    QObject::connect(&library, &ComponentLibrary::componentRemoved,
                     [&removed](const QString& ref) { removed.append(ref); });

    CHECK(library.remove(made));
    CHECK(removed == QStringList{made});
    CHECK(library.find(made) == nullptr);
    CHECK_FALSE(QFileInfo::exists(folder));
    REQUIRE(trash.count() == 1);
    CHECK(trash.entries().front().kind == QStringLiteral("component"));

    CHECK(undo.undo(undo.latest().value(QStringLiteral("id")).toString()).isEmpty());
    library.reload();
    CHECK(library.find(made) != nullptr);
    CHECK(QFileInfo::exists(folder));
}

TEST_CASE("R10: the component details map has every component and keeps pace with the library")
{
    QTemporaryDir mine;
    REQUIRE(mine.isValid());
    ComponentLibrary library(examplesFolder(), pathOf(mine));
    const int before = library.revision();
    const QVariantMap details = library.details();
    CHECK(details.size() == library.examples().size() + library.mine().size());
    for (const QVariant& each : library.examples()) {
        const QVariantMap entry = each.toMap();
        const QString ref = entry.value(QStringLiteral("ref")).toString();
        INFO(ref.toStdString());
        REQUIRE(details.contains(ref));
        CHECK(details.value(ref).toMap() == library.info(ref));
        CHECK(details.value(ref).toMap().value(QStringLiteral("icon")).toString()
              == entry.value(QStringLiteral("icon")).toString());
    }
    CHECK(library.details().value(QStringLiteral("mine/none")).toMap().isEmpty());
    const QString made = library.add(QStringLiteral("Pace"));
    CHECK(library.revision() > before);
    REQUIRE_FALSE(made.isEmpty());
    CHECK(library.details().contains(made));
    CHECK(library.details().value(made).toMap().value(QStringLiteral("name")).toString() == QStringLiteral("Pace"));
}

TEST_CASE("R12: the component shelf follows the interface language when it changes")
{
    Application application;
    QTemporaryDir mine;
    REQUIRE(mine.isValid());
    std::unique_ptr<ComponentLibrary> library;
    {
        const MarkingTranslator first(QStringLiteral("A:"));
        library = std::make_unique<ComponentLibrary>(examplesFolder(), pathOf(mine));
        const QVariantList shelf = library->examples();
        REQUIRE(shelf.size() == 5);
        for (const QVariant& each : shelf) {
            const QVariantMap shown = each.toMap();
            CAPTURE(shown.value(QStringLiteral("ref")).toString().toStdString());
            CHECK(shown.value(QStringLiteral("name")).toString().startsWith(QStringLiteral("A:")));
            CHECK(shown.value(QStringLiteral("description")).toString().startsWith(QStringLiteral("A:")));
            for (const QVariant& prop : shown.value(QStringLiteral("props")).toList()) {
                CAPTURE(prop.toMap().value(QStringLiteral("name")).toString().toStdString());
                CHECK(prop.toMap().value(QStringLiteral("label")).toString().startsWith(QStringLiteral("A:")));
            }
        }
        REQUIRE(library->find(QStringLiteral("examples/burst")) != nullptr);
        CHECK(library->find(QStringLiteral("examples/burst"))->name.startsWith(QStringLiteral("A:")));
    }
    {
        const MarkingTranslator second(QStringLiteral("B:"));
        int changed = 0;
        QObject::connect(library.get(), &ComponentLibrary::componentsChanged, [&changed] { ++changed; });
        library->retranslate();
        CHECK(changed == 1);
        const QVariantList shelf = library->examples();
        REQUIRE(shelf.size() == 5);
        for (const QVariant& each : shelf) {
            const QVariantMap shown = each.toMap();
            CAPTURE(shown.value(QStringLiteral("ref")).toString().toStdString());
            CHECK(shown.value(QStringLiteral("name")).toString().startsWith(QStringLiteral("B:")));
            CHECK(shown.value(QStringLiteral("description")).toString().startsWith(QStringLiteral("B:")));
            for (const QVariant& prop : shown.value(QStringLiteral("props")).toList()) {
                CAPTURE(prop.toMap().value(QStringLiteral("name")).toString().toStdString());
                CHECK(prop.toMap().value(QStringLiteral("label")).toString().startsWith(QStringLiteral("B:")));
            }
        }
        REQUIRE(library->find(QStringLiteral("examples/burst")) != nullptr);
        CHECK(library->find(QStringLiteral("examples/burst"))->name.startsWith(QStringLiteral("B:")));
    }
    library.reset();
}
