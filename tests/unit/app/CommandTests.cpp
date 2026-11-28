#include "CommandTable.h"
#include "Commands.h"
#include "DeviceCommands.h"
#include "SettingsCatalog.h"
#include "ShortcutModel.h"
#include "UndoActions.h"

#include <doctest/doctest.h>

#include <QFile>
#include <QKeyEvent>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <algorithm>
#include <iterator>
#include <optional>
#include <vector>

using gs::app::Command;
using gs::app::Commands;
using gs::app::CommandScope;
using gs::app::CommandTable;
using gs::app::DeviceFacts;
using gs::app::ShortcutMap;

namespace {

class FakeHost final : public gs::app::DeviceCommandHost
{
public:
    std::vector<DeviceFacts> list;
    std::vector<gs::app::EditorFacts> sessions;
    bool retry = false;
    QStringList calls;

    DeviceFacts& add(const QString& serial)
    {
        DeviceFacts facts;
        facts.serial = serial;
        facts.name = serial + QStringLiteral(" phone");
        list.push_back(facts);
        return list.back();
    }

    gs::app::EditorFacts& open(const QString& key)
    {
        gs::app::EditorFacts facts;
        facts.key = key;
        sessions.push_back(facts);
        return sessions.back();
    }

    [[nodiscard]] std::vector<DeviceFacts> devices() const override { return list; }
    [[nodiscard]] std::vector<gs::app::EditorFacts> editors() const override { return sessions; }
    [[nodiscard]] std::optional<gs::app::EditorFacts> editor(const QString& key) const override
    {
        const auto found = std::ranges::find(sessions, key, &gs::app::EditorFacts::key);
        return found == sessions.end() ? std::nullopt : std::optional(*found);
    }
    [[nodiscard]] std::optional<DeviceFacts> device(const QString& serial) const override
    {
        const auto found = std::ranges::find(list, serial, &DeviceFacts::serial);
        return found == list.end() ? std::nullopt : std::optional(*found);
    }
    [[nodiscard]] bool canRetryAdb() const override { return retry; }

    void retryAdb() override { calls.append(QStringLiteral("retry")); }
    void connectDevice(const QString& serial) override { calls.append(QStringLiteral("connect ") + serial); }
    void connectWithoutWindow(const QString& serial) override
    {
        calls.append(QStringLiteral("connect-headless ") + serial);
    }
    void disconnectDevice(const QString& serial) override { calls.append(QStringLiteral("disconnect ") + serial); }
    void showWindow(const QString& serial) override { calls.append(QStringLiteral("show ") + serial); }
    void showAdbConsole(const QString& serial) override { calls.append(QStringLiteral("console ") + serial); }
    void setTransport(const QString& serial, int transport) override
    {
        calls.append(QStringLiteral("transport %1 %2").arg(serial).arg(transport));
    }
    void setMuted(const QString& serial, bool muted) override
    {
        calls.append(QStringLiteral("mute %1 %2").arg(serial).arg(muted ? 1 : 0));
    }
    void setVolume(const QString& serial, double volume) override
    {
        calls.append(QStringLiteral("volume %1 %2").arg(serial).arg(volume, 0, 'f', 1));
    }
    void setScreenOff(const QString& serial, bool off) override
    {
        calls.append(QStringLiteral("screen %1 %2").arg(serial).arg(off ? 1 : 0));
    }
    void wakeScreen(const QString& serial) override
    {
        calls.append(QStringLiteral("wake ") + serial);
    }
    void setOrientation(const QString& serial, int orientation) override
    {
        calls.append(QStringLiteral("orientation %1 %2").arg(serial).arg(orientation));
    }
    void pressKey(const QString& serial, int keycode) override
    {
        calls.append(QStringLiteral("key %1 %2").arg(serial).arg(keycode));
    }
    void setDiagnostics(const QString& serial, bool shown) override
    {
        calls.append(QStringLiteral("diagnostics %1 %2").arg(serial).arg(shown ? 1 : 0));
    }
    void setFullScreen(const QString& serial, bool on) override
    {
        calls.append(QStringLiteral("fullscreen %1 %2").arg(serial).arg(on ? 1 : 0));
    }
    void setMini(const QString& serial, bool on) override
    {
        calls.append(QStringLiteral("mini %1 %2").arg(serial).arg(on ? 1 : 0));
    }
    void showAtActualSize(const QString& serial) override
    {
        calls.append(QStringLiteral("actual ") + serial);
    }
    void setEditing(const QString& serial, bool on) override
    {
        calls.append(QStringLiteral("editing %1 %2").arg(serial).arg(on ? 1 : 0));
    }
    void editorAction(const QString& serial, const QString& action) override
    {
        calls.append(QStringLiteral("editor %1 %2").arg(serial, action));
    }
    void setMeasuringLatency(const QString& serial, bool on) override
    {
        calls.append(QStringLiteral("latency %1 %2").arg(serial).arg(on ? 1 : 0));
    }
    void toggleToolbar(const QString& serial) override
    {
        calls.append(QStringLiteral("toolbar %1").arg(serial));
    }
    void focusToolbar(const QString& serial) override
    {
        calls.append(QStringLiteral("focus %1").arg(serial));
    }
    void setKeymap(const QString& serial, bool on) override
    {
        calls.append(QStringLiteral("keymap %1 %2").arg(serial).arg(on ? 1 : 0));
    }
    void setCameraLocked(const QString& serial, bool locked) override
    {
        calls.append(QStringLiteral("camera %1 %2").arg(serial).arg(locked ? 1 : 0));
    }
    void setKeyHints(const QString& serial, bool shown) override
    {
        calls.append(QStringLiteral("hints %1 %2").arg(serial).arg(shown ? 1 : 0));
    }
    void stepProfile(const QString& serial, int step) override
    {
        calls.append(QStringLiteral("profile %1 %2").arg(serial).arg(step));
    }
    void endWireless(const QString& serial) override { calls.append(QStringLiteral("end ") + serial); }
    void connectOverNetwork(const QString& serial, const QString& name) override
    {
        calls.append(QStringLiteral("network %1 %2").arg(serial, name));
    }
    void showSystemPanel(const QString& serial, gs::protocol::SystemPanelAction action) override
    {
        calls.append(QStringLiteral("panel %1 %2").arg(serial).arg(static_cast<int>(action)));
    }
    void saveScreenshot(const QString& serial) override { calls.append(QStringLiteral("shot ") + serial); }
    void copyScreenshot(const QString& serial) override { calls.append(QStringLiteral("shotcopy ") + serial); }
    void requestReboot(const QString& serial, int mode) override
    {
        calls.append(QStringLiteral("reboot %1 %2").arg(serial).arg(mode));
    }
    void forgetPhone(const QString& serial) override { calls.append(QStringLiteral("forget ") + serial); }
};

}

TEST_CASE("command ids are dotted lower camel case words")
{
    CHECK(CommandTable::validId(u"device.mute"));
    CHECK(CommandTable::validId(u"device.orientation.follow"));
    CHECK(CommandTable::validId(u"device.appSwitch"));
    CHECK(CommandTable::validId(u"adb.retry"));
    CHECK_FALSE(CommandTable::validId(QStringView{}));
    CHECK_FALSE(CommandTable::validId(u"device"));
    CHECK_FALSE(CommandTable::validId(u"Device.mute"));
    CHECK_FALSE(CommandTable::validId(u"device..mute"));
    CHECK_FALSE(CommandTable::validId(u"device."));
    CHECK_FALSE(CommandTable::validId(u".device"));
    CHECK_FALSE(CommandTable::validId(u"device.mute-1"));
    CHECK_FALSE(CommandTable::validId(u"device.1x"));
    CHECK(CommandTable::validId(QStringLiteral("device.") + QString(57, u'a')));
    CHECK_FALSE(CommandTable::validId(QStringLiteral("device.") + QString(58, u'a')));
}

TEST_CASE("a command table takes each id once, and only with an action")
{
    CommandTable table;
    Command command;
    command.id = QStringLiteral("test.one");
    command.run = [](const QString&) {};
    CHECK(table.add(command) == CommandTable::Result::Added);
    CHECK(table.add(command) == CommandTable::Result::DuplicateId);
    Command nameless = command;
    nameless.id = QStringLiteral("Test");
    CHECK(table.add(nameless) == CommandTable::Result::InvalidId);
    Command idle;
    idle.id = QStringLiteral("test.two");
    CHECK(table.add(idle) == CommandTable::Result::NoAction);
    REQUIRE(table.find(u"test.one") != nullptr);
    CHECK(table.find(u"test.two") == nullptr);
    CHECK(table.all().size() == 1);
    REQUIRE(table.find(u"test.one")->enabled);
    CHECK(table.find(u"test.one")->enabled(QString()));
    CHECK(table.problems().isEmpty());
}

TEST_CASE("R11: a command registered twice, with an id not of this form, or with nothing to do is reported "
          "in every build, and the real table has none")
{
    FakeHost host;
    const Commands commands(host);
    CHECK(commands.table().problems().isEmpty());

    CommandTable table;
    Command command;
    command.id = QStringLiteral("test.one");
    command.run = [](const QString&) {};
    CHECK(table.add(command) == CommandTable::Result::Added);
    table.recordProblem(QStringLiteral("a command is registered twice: test.one"));
    Command again = command;
    CHECK(table.add(again) == CommandTable::Result::DuplicateId);
    REQUIRE(table.problems().size() == 1);
    CHECK(table.problems().front().contains(QStringLiteral("test.one")));
}

TEST_CASE("the registered command ids match the snapshot")
{
    FakeHost host;
    const Commands commands(host);
    QStringList ids;
    for (const Command& command : commands.table().all()) {
        ids.append(command.id);
        CHECK_MESSAGE(command.title[0] != '\0', command.id.toStdString());
        CHECK(command.enabled != nullptr);
    }
    std::ranges::sort(ids);

    QFile file(QStringLiteral(GS_APP_TEST_DATA_DIR "/command-ids.txt"));
    REQUIRE(file.open(QIODevice::ReadOnly | QIODevice::Text));
    QString text = QString::fromUtf8(file.readAll());
    if (text.startsWith(QChar(0xFEFF))) {
        text.remove(0, 1);
    }
    QStringList expected;
    for (const QString& line : text.split(u'\n')) {
        if (!line.trimmed().isEmpty()) {
            expected.append(line.trimmed());
        }
    }
    std::ranges::sort(expected);
    QStringList unlisted;
    QStringList unregistered;
    std::ranges::copy_if(ids, std::back_inserter(unlisted),
                         [&expected](const QString& id) { return !expected.contains(id); });
    std::ranges::copy_if(expected, std::back_inserter(unregistered),
                         [&ids](const QString& id) { return !ids.contains(id); });
    CHECK_MESSAGE(unlisted.isEmpty(), "registered, not in command-ids.txt: " << unlisted.join(u", ").toStdString());
    CHECK_MESSAGE(unregistered.isEmpty(), "in command-ids.txt, not registered: " << unregistered.join(u", ").toStdString());
    CHECK(ids == expected);
}

TEST_CASE("device commands are available as the device's state allows, and act on that device")
{
    FakeHost host;
    host.add(QStringLiteral("A")).canConnect = true;
    host.add(QStringLiteral("B")).connected = true;
    Commands commands(host);

    CHECK(commands.isEnabled(QStringLiteral("device.mirror"), QStringLiteral("A")));
    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.mirror"), QStringLiteral("B")));
    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.mirror"), QStringLiteral("missing")));
    CHECK(commands.trigger(QStringLiteral("device.mirror"), QStringLiteral("A")));
    CHECK_FALSE(commands.trigger(QStringLiteral("device.mirror"), QStringLiteral("B")));
    CHECK(commands.isEnabled(QStringLiteral("device.disconnect"), QStringLiteral("B")));
    CHECK(commands.trigger(QStringLiteral("device.back"), QStringLiteral("B")));
    CHECK(commands.trigger(QStringLiteral("device.home"), QStringLiteral("B")));
    CHECK(commands.trigger(QStringLiteral("device.appSwitch"), QStringLiteral("B")));
    CHECK_FALSE(commands.trigger(QStringLiteral("device.back"), QStringLiteral("A")));
    CHECK(host.calls == QStringList{QStringLiteral("connect A"), QStringLiteral("key B 4"), QStringLiteral("key B 3"),
                                    QStringLiteral("key B 187")});
}

TEST_CASE("R12: the ADB console is offered for a phone that adb can reach, and it opens that phone's console")
{
    FakeHost host;
    DeviceFacts& phone = host.add(QStringLiteral("A"));
    phone.adbConsole = true;
    Commands commands(host);
    CHECK(commands.isEnabled(QStringLiteral("device.adbConsole"), QStringLiteral("A")));
    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.adbConsole"), QStringLiteral("missing")));
    CHECK(commands.trigger(QStringLiteral("device.adbConsole"), QStringLiteral("A")));
    CHECK(host.calls == QStringList{QStringLiteral("console A")});

    host.calls.clear();
    host.list.front().adbConsole = false;
    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.adbConsole"), QStringLiteral("A")));
    CHECK_FALSE(commands.trigger(QStringLiteral("device.adbConsole"), QStringLiteral("A")));
    CHECK(host.calls.isEmpty());
}

TEST_CASE("R12: a phone can connect without mirroring, and a headless session counts as served but not as mirroring")
{
    FakeHost host;
    DeviceFacts& phone = host.add(QStringLiteral("A"));
    phone.canConnectWithoutWindow = true;
    Commands commands(host);
    CHECK(commands.isEnabled(QStringLiteral("device.connectWithoutWindow"), QStringLiteral("A")));
    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.connectWithoutWindow"), QStringLiteral("missing")));
    CHECK(commands.trigger(QStringLiteral("device.connectWithoutWindow"), QStringLiteral("A")));
    CHECK(host.calls == QStringList{QStringLiteral("connect-headless A")});

    host.calls.clear();
    host.list.front().canConnectWithoutWindow = false;
    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.connectWithoutWindow"), QStringLiteral("A")));

    DeviceFacts headless;
    headless.serial = QStringLiteral("B");
    headless.headless = true;
    headless.apps = true;
    headless.files = true;
    headless.screenshot = true;
    headless.screenControl = true;
    headless.rotationControl = true;
    headless.systemPanel = true;
    host.list.push_back(headless);
    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.mirror"), QStringLiteral("B")));
    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.connectWithoutWindow"), QStringLiteral("B")));
    CHECK(commands.isEnabled(QStringLiteral("device.apps"), QStringLiteral("B")));
    CHECK(commands.isEnabled(QStringLiteral("device.files"), QStringLiteral("B")));
    CHECK(commands.isEnabled(QStringLiteral("device.screenshot"), QStringLiteral("B")));
    CHECK(commands.isEnabled(QStringLiteral("device.screenOff"), QStringLiteral("B")));
    CHECK(commands.isEnabled(QStringLiteral("device.home"), QStringLiteral("B")) == false);
    CHECK(commands.isEnabled(QStringLiteral("mirror.record"), QStringLiteral("B")) == false);
}

TEST_CASE("R12: a phone with a remembered record can be forgotten, and forgetting is a command like the rest")
{
    FakeHost host;
    DeviceFacts& phone = host.add(QStringLiteral("A"));
    phone.canForget = true;
    Commands commands(host);

    CHECK(commands.title(QStringLiteral("device.connectWithoutWindow"), QStringLiteral("A")) ==
          QStringLiteral("Connect without mirroring"));
    CHECK(commands.isEnabled(QStringLiteral("device.forget"), QStringLiteral("A")));
    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.forget"), QStringLiteral("missing")));
    CHECK(commands.trigger(QStringLiteral("device.forget"), QStringLiteral("A")));
    CHECK(host.calls == QStringList{QStringLiteral("forget A")});

    host.calls.clear();
    host.list.front().canForget = false;
    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.forget"), QStringLiteral("A")));
    CHECK_FALSE(commands.trigger(QStringLiteral("device.forget"), QStringLiteral("A")));
    CHECK(host.calls.isEmpty());
}

TEST_CASE("toggles report their state and name what they will do")
{
    FakeHost host;
    DeviceFacts& phone = host.add(QStringLiteral("B"));
    phone.connected = true;
    phone.audio = true;
    phone.screenControl = true;
    Commands commands(host);

    CHECK(commands.title(QStringLiteral("device.mute"), QStringLiteral("B")) == QStringLiteral("Mute"));
    CHECK_FALSE(commands.isChecked(QStringLiteral("device.mute"), QStringLiteral("B")));
    CHECK(commands.trigger(QStringLiteral("device.mute"), QStringLiteral("B")));
    host.list.front().muted = true;
    CHECK(commands.isChecked(QStringLiteral("device.mute"), QStringLiteral("B")));
    CHECK(commands.title(QStringLiteral("device.mute"), QStringLiteral("B")) == QStringLiteral("Unmute"));
    CHECK(commands.trigger(QStringLiteral("device.mute"), QStringLiteral("B")));

    CHECK(commands.title(QStringLiteral("device.screenOff"), QStringLiteral("B")) ==
          QStringLiteral("Turn the screen off"));
    host.list.front().screenOff = true;
    CHECK(commands.title(QStringLiteral("device.screenOff"), QStringLiteral("B")) ==
          QStringLiteral("Turn the screen on"));
    CHECK(commands.trigger(QStringLiteral("device.screenOff"), QStringLiteral("B")));
    CHECK(host.calls ==
          QStringList{QStringLiteral("mute B 1"), QStringLiteral("mute B 0"), QStringLiteral("screen B 0")});

    host.calls.clear();
    CHECK(commands.title(QStringLiteral("device.wake"), QStringLiteral("B")) ==
          QStringLiteral("Wake the phone screen"));
    CHECK(commands.isEnabled(QStringLiteral("device.wake"), QStringLiteral("B")));
    CHECK(commands.trigger(QStringLiteral("device.wake"), QStringLiteral("B")));
    CHECK(host.calls == QStringList{QStringLiteral("wake B")});
    host.list.front().screenControl = false;
    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.wake"), QStringLiteral("B")));

    host.calls.clear();
    CHECK(commands.title(QStringLiteral("device.power"), QStringLiteral("B")) == QStringLiteral("Power button"));
    CHECK(commands.isEnabled(QStringLiteral("device.power"), QStringLiteral("B")));
    CHECK(commands.trigger(QStringLiteral("device.power"), QStringLiteral("B")));
    CHECK(host.calls == QStringList{QStringLiteral("key B 26")});
}

TEST_CASE("the toolbar command belongs to the mirror window, has no key until the user gives it one, and acts on its device")
{
    FakeHost host;
    host.add(QStringLiteral("A"));
    host.add(QStringLiteral("B")).connected = true;
    Commands commands(host);
    const QString id = QStringLiteral("device.toolbar");

    const Command* toolbar = commands.table().find(id);
    REQUIRE(toolbar != nullptr);
    CHECK(toolbar->scope == CommandScope::Mirror);
    CHECK(toolbar->target == gs::app::CommandTarget::Device);
    CHECK(toolbar->shortcut == QKeyCombination());
    CHECK(commands.shortcutText(id).isEmpty());
    CHECK(commands.title(id, QStringLiteral("B")) == QStringLiteral("Show or hide the toolbar"));

    CHECK_FALSE(commands.trigger(id, QStringLiteral("A")));
    CHECK(commands.trigger(id, QStringLiteral("B")));
    CHECK(host.calls == QStringList{QStringLiteral("toolbar B")});
}

TEST_CASE("R12: the focus toolbar command belongs to the mirror window, is on F6 by default and acts on its device")
{
    FakeHost host;
    host.add(QStringLiteral("A"));
    host.add(QStringLiteral("B")).connected = true;
    Commands commands(host);
    const QString id = QStringLiteral("device.focusToolbar");
    const QKeyCombination f6(Qt::Key_F6);

    const Command* focus = commands.table().find(id);
    REQUIRE(focus != nullptr);
    CHECK(focus->scope == CommandScope::Mirror);
    CHECK(focus->target == gs::app::CommandTarget::Device);
    CHECK(focus->shortcut == f6);
    CHECK(commands.shortcutText(id) == QStringLiteral("F6"));
    CHECK(commands.match(f6, CommandScope::Mirror) == id);
    CHECK(commands.match(f6, CommandScope::Hub).isEmpty());
    CHECK(commands.icon(id) == QStringLiteral("panel-top"));
    CHECK(commands.title(id, QStringLiteral("B")) == QStringLiteral("Focus the toolbar"));
    for (const Command& command : commands.table().all()) {
        if (command.id != id) {
            CHECK_MESSAGE(command.shortcut != f6, command.id.toStdString());
        }
    }

    CHECK_FALSE(commands.isEnabled(id, QStringLiteral("A")));
    CHECK_FALSE(commands.trigger(id, QStringLiteral("A")));
    CHECK(commands.isEnabled(id, QStringLiteral("B")));
    host.list.back().mini = true;
    CHECK_FALSE(commands.isEnabled(id, QStringLiteral("B")));
    host.list.back().mini = false;
    host.list.back().editing = true;
    CHECK_FALSE(commands.isEnabled(id, QStringLiteral("B")));
    host.list.back().editing = false;
    CHECK(commands.trigger(id, QStringLiteral("B")));
    CHECK(host.calls == QStringList{QStringLiteral("focus B")});
}

TEST_CASE("full screen belongs to the mirror window, is on F11 by default and toggles for the device it acts on")
{
    FakeHost host;
    host.add(QStringLiteral("A"));
    host.add(QStringLiteral("B")).connected = true;
    Commands commands(host);
    const QString id = QStringLiteral("device.fullscreen");
    const QKeyCombination f11(Qt::Key_F11);

    const Command* fullScreen = commands.table().find(id);
    REQUIRE(fullScreen != nullptr);
    CHECK(fullScreen->scope == CommandScope::Mirror);
    CHECK(fullScreen->target == gs::app::CommandTarget::Device);
    CHECK(fullScreen->shortcut == f11);
    CHECK(commands.shortcutText(id) == QStringLiteral("F11"));
    CHECK(commands.match(f11, CommandScope::Mirror) == id);
    CHECK(commands.match(f11, CommandScope::Hub).isEmpty());

    CHECK_FALSE(commands.isEnabled(id, QStringLiteral("A")));
    CHECK_FALSE(commands.trigger(id, QStringLiteral("A")));
    CHECK(commands.isEnabled(id, QStringLiteral("B")));
    CHECK_FALSE(commands.isChecked(id, QStringLiteral("B")));
    CHECK(commands.title(id, QStringLiteral("B")) == QStringLiteral("Full screen"));
    CHECK(commands.trigger(id, QStringLiteral("B")));
    host.list.back().fullScreen = true;
    CHECK(commands.isChecked(id, QStringLiteral("B")));
    CHECK(commands.title(id, QStringLiteral("B")) == QStringLiteral("Exit full screen"));
    CHECK(commands.trigger(id, QStringLiteral("B")));
    host.list.back().connected = false;
    CHECK_FALSE(commands.isEnabled(id, QStringLiteral("B")));
    CHECK_FALSE(commands.trigger(id, QStringLiteral("B")));
    CHECK(host.calls == QStringList{QStringLiteral("fullscreen B 1"), QStringLiteral("fullscreen B 0")});
}

TEST_CASE("the mini window belongs to the mirror window, has no default key and toggles for its device (INP-024)")
{
    FakeHost host;
    host.add(QStringLiteral("B")).connected = true;
    Commands commands(host);
    const QString id = QStringLiteral("device.mini");

    const Command* mini = commands.table().find(id);
    REQUIRE(mini != nullptr);
    CHECK(mini->scope == CommandScope::Mirror);
    CHECK(mini->target == gs::app::CommandTarget::Device);
    CHECK(mini->shortcut == QKeyCombination());
    CHECK(commands.title(id, QStringLiteral("B")) == QStringLiteral("Shrink to a mini window on top"));
    CHECK(commands.trigger(id, QStringLiteral("B")));
    host.list.back().mini = true;
    CHECK(commands.isChecked(id, QStringLiteral("B")));
    CHECK(commands.title(id, QStringLiteral("B")) == QStringLiteral("Restore from the mini window"));
    CHECK(commands.trigger(id, QStringLiteral("B")));
    CHECK(host.calls == QStringList{QStringLiteral("mini B 1"), QStringLiteral("mini B 0")});
}

TEST_CASE("R10: the actual pixel size command belongs to the mirror window, has no default key and needs a picture")
{
    FakeHost host;
    host.add(QStringLiteral("A")).connected = true;
    DeviceFacts& blind = host.add(QStringLiteral("B"));
    blind.connected = true;
    blind.noPicture = true;
    Commands commands(host);
    const QString id = QStringLiteral("mirror.pixelPerfect");

    const Command* command = commands.table().find(id);
    REQUIRE(command != nullptr);
    CHECK(command->scope == CommandScope::Mirror);
    CHECK(command->target == gs::app::CommandTarget::Device);
    CHECK(command->shortcut == QKeyCombination());
    CHECK(commands.shortcutText(id).isEmpty());
    CHECK(commands.icon(id) == QStringLiteral("square"));
    CHECK(commands.title(id, QStringLiteral("A")) == QStringLiteral("Actual pixel size"));

    CHECK(commands.isEnabled(id, QStringLiteral("A")));
    CHECK_FALSE(commands.isEnabled(id, QStringLiteral("B")));
    CHECK_FALSE(commands.trigger(id, QStringLiteral("B")));
    host.list.front().mini = true;
    CHECK_FALSE(commands.isEnabled(id, QStringLiteral("A")));
    host.list.front().mini = false;
    host.list.front().editing = true;
    CHECK_FALSE(commands.isEnabled(id, QStringLiteral("A")));
    host.list.front().editing = false;

    CHECK(commands.trigger(id, QStringLiteral("A")));
    CHECK(host.calls == QStringList{QStringLiteral("actual A")});
    host.list.front().connected = false;
    CHECK_FALSE(commands.trigger(id, QStringLiteral("A")));
    CHECK(host.calls.size() == 1);
}

TEST_CASE("key mapping and the camera lock belong to the mirror window, have no default keys and act on its device (ADR-0070)")
{
    FakeHost host;
    host.add(QStringLiteral("A"));
    host.add(QStringLiteral("B")).connected = true;
    Commands commands(host);
    const QString keymap = QStringLiteral("device.keymap");
    const QString camera = QStringLiteral("device.cameraLock");
    const QString hints = QStringLiteral("device.keyHints");

    for (const QString& id : {keymap, camera, hints}) {
        const Command* command = commands.table().find(id);
        REQUIRE(command != nullptr);
        CHECK(command->scope == CommandScope::Mirror);
        CHECK(command->target == gs::app::CommandTarget::Device);
        CHECK(command->shortcut == QKeyCombination());
    }
    CHECK(commands.match(QKeyCombination(Qt::Key_QuoteLeft), CommandScope::Mirror).isEmpty());

    CHECK_FALSE(commands.isEnabled(keymap, QStringLiteral("A")));
    CHECK_FALSE(commands.isEnabled(keymap, QStringLiteral("B")));
    CHECK_FALSE(commands.isEnabled(camera, QStringLiteral("B")));
    host.list.back().hasProfile = true;
    CHECK(commands.title(keymap, QStringLiteral("B")) == QStringLiteral("Turn on key mapping"));
    CHECK_FALSE(commands.isEnabled(camera, QStringLiteral("B")));
    CHECK(commands.trigger(keymap, QStringLiteral("B")));
    host.list.back().keymap = true;
    CHECK(commands.isChecked(keymap, QStringLiteral("B")));
    CHECK(commands.title(keymap, QStringLiteral("B")) == QStringLiteral("Turn off key mapping"));
    CHECK(commands.trigger(keymap, QStringLiteral("B")));

    CHECK(commands.isEnabled(camera, QStringLiteral("B")));
    CHECK(commands.trigger(camera, QStringLiteral("B")));

    CHECK(commands.isEnabled(hints, QStringLiteral("B")));
    CHECK(commands.title(hints, QStringLiteral("B")) == QStringLiteral("Show key hints"));
    CHECK(commands.trigger(hints, QStringLiteral("B")));
    host.list.back().keyHints = true;
    CHECK(commands.isChecked(hints, QStringLiteral("B")));
    CHECK(commands.title(hints, QStringLiteral("B")) == QStringLiteral("Hide key hints"));
    CHECK(commands.trigger(hints, QStringLiteral("B")));
    CHECK(host.calls == QStringList{QStringLiteral("keymap B 1"), QStringLiteral("keymap B 0"),
                                    QStringLiteral("camera B 1"), QStringLiteral("hints B 1"),
                                    QStringLiteral("hints B 0")});
}

TEST_CASE("the Edit/Try switch belongs to the editor, has no default key, and while trying only it and saving stay on (EDT-008)")
{
    FakeHost host;
    host.add(QStringLiteral("B")).connected = true;
    Commands commands(host);
    const QString id = QStringLiteral("editor.playtest");
    const QString key = gs::app::mirrorEditorKey(QStringLiteral("B"));
    const Command* playtest = commands.table().find(id);
    REQUIRE(playtest != nullptr);
    CHECK(playtest->scope == gs::app::bothScopes(CommandScope::Mirror, CommandScope::Editor));
    CHECK(playtest->target == gs::app::CommandTarget::Editor);
    CHECK(playtest->shortcut == QKeyCombination());
    CHECK_FALSE(commands.isEnabled(id, key));

    host.open(key);
    CHECK(commands.isEnabled(id, key));
    CHECK(commands.title(id, key) == QStringLiteral("Try the key mapping"));
    CHECK(commands.trigger(id, key));

    host.sessions.back().trying = true;
    CHECK(commands.isChecked(id, key));
    CHECK(commands.title(id, key) == QStringLiteral("Back to editing the key mapping"));
    for (const char* inert : {"editor.undo", "editor.redo", "editor.delete", "editor.duplicate", "editor.selectAll"}) {
        CHECK_FALSE_MESSAGE(commands.isEnabled(QString::fromLatin1(inert), key), inert);
    }
    CHECK(commands.isEnabled(QStringLiteral("editor.save"), key));
    CHECK(commands.trigger(id, key));
    CHECK(commands.trigger(QStringLiteral("editor.save"), key));
    host.sessions.back().trying = false;
    CHECK_FALSE(commands.isChecked(id, key));
    CHECK(commands.title(id, key) == QStringLiteral("Try the key mapping"));
    CHECK(commands.isEnabled(QStringLiteral("editor.undo"), key));
    host.sessions.back().logic = true;
    CHECK(commands.isEnabled(QStringLiteral("editor.undo"), key));
    CHECK(commands.isEnabled(QStringLiteral("editor.redo"), key));
    CHECK_FALSE(commands.isEnabled(QStringLiteral("editor.delete"), key));
    host.sessions.back().logic = false;
    CHECK_FALSE(commands.isEnabled(QStringLiteral("editor.delete"), key));
    host.sessions.back().selectable = true;
    CHECK(commands.isEnabled(QStringLiteral("editor.delete"), key));
    CHECK(host.calls == QStringList{QStringLiteral("editor mirror/B try"), QStringLiteral("editor mirror/B edit"),
                                    QStringLiteral("editor mirror/B save")});
}

TEST_CASE("R12: an editor session opens and closes on its own, without a device, and its keys name that session alone")
{
    FakeHost host;
    host.add(QStringLiteral("B")).connected = true;
    Commands commands(host);
    CHECK_FALSE(commands.trigger(QStringLiteral("editor.delete"), QStringLiteral("profile/aa")));

    host.open(gs::app::windowEditorKey(QStringLiteral("aa")));
    host.sessions.back().selectable = true;
    CHECK(commands.isEnabled(QStringLiteral("editor.delete"), QStringLiteral("profile/aa")));
    CHECK(commands.isEnabled(QStringLiteral("editor.delete"), gs::app::windowEditorKey(QStringLiteral("aa"))));
    CHECK_FALSE(commands.isEnabled(QStringLiteral("editor.delete"), QStringLiteral("aa")));
    CHECK(commands.trigger(QStringLiteral("editor.delete"), QStringLiteral("profile/aa")));
    CHECK(commands.trigger(QStringLiteral("editor.duplicate"), QStringLiteral("profile/aa")));
    CHECK(commands.trigger(QStringLiteral("editor.selectAll"), QStringLiteral("profile/aa")));
    CHECK(host.calls == QStringList{QStringLiteral("editor profile/aa delete"),
                                    QStringLiteral("editor profile/aa duplicate"),
                                    QStringLiteral("editor profile/aa selectAll")});
}

TEST_CASE("R12: the command list names an editor of an open mirror window by its session, and leaves it unnamed without one")
{
    FakeHost host;
    host.add(QStringLiteral("B")).connected = true;
    Commands commands(host);
    const Command* play = commands.table().find(QStringLiteral("editor.playtest"));
    REQUIRE(play != nullptr);
    CHECK(Commands::listedTarget(*play, QStringLiteral("B")) == QStringLiteral("mirror/B"));
    CHECK(Commands::listedTarget(*play, QString()) == QString());
    CHECK(commands.targetOf(QStringLiteral("editor.playtest")) == gs::app::CommandTarget::Editor);
    CHECK(commands.targetOf(QStringLiteral("device.back")) == gs::app::CommandTarget::Device);
    CHECK(commands.targetOf(QStringLiteral("nowhere")) == gs::app::CommandTarget::None);
}

TEST_CASE("the next and previous profile belong to the mirror window, have no default keys and need a profile (ADR-0070)")
{
    FakeHost host;
    host.add(QStringLiteral("A")).connected = true;
    Commands commands(host);
    const QString next = QStringLiteral("device.profile.next");
    const QString previous = QStringLiteral("device.profile.previous");
    for (const QString& id : {next, previous}) {
        const Command* command = commands.table().find(id);
        REQUIRE(command != nullptr);
        CHECK(command->scope == CommandScope::Mirror);
        CHECK(command->target == gs::app::CommandTarget::Device);
        CHECK(command->shortcut == QKeyCombination());
        CHECK_FALSE(commands.isEnabled(id, QStringLiteral("A")));
    }
    host.list.back().profiles = 2;
    CHECK(commands.trigger(next, QStringLiteral("A")));
    CHECK(commands.trigger(previous, QStringLiteral("A")));
    CHECK(host.calls == QStringList{QStringLiteral("profile A 1"), QStringLiteral("profile A -1")});
}

TEST_CASE("while typing into the phone only the command palette, key mapping and the camera lock keep their keys (ADR-0070)")
{
    FakeHost host;
    Commands commands(host);
    CHECK(gs::app::passesTyping(u"app.commandPalette"));
    CHECK(gs::app::passesTyping(u"device.keymap"));
    CHECK(gs::app::passesTyping(u"device.cameraLock"));
    CHECK(commands.table().find(QStringLiteral("app.commandPalette")) != nullptr);
    CHECK_FALSE(gs::app::passesTyping(u"device.fullscreen"));
    CHECK_FALSE(gs::app::passesTyping(u"device.back"));
    CHECK_FALSE(gs::app::passesTyping(QStringView{}));
}

TEST_CASE("F11 is free in the mirror scope, and full screen gives it up and gets it back like any default")
{
    FakeHost host;
    Commands commands(host);
    const QString id = QStringLiteral("device.fullscreen");
    const QKeyCombination f11(Qt::Key_F11);
    const auto conflicted = [&commands](const QString& command) {
        const std::vector<gs::app::ShortcutInfo> list = commands.shortcutList();
        const auto entry = std::ranges::find(list, command, &gs::app::ShortcutInfo::id);
        return entry != list.end() && entry->conflicted;
    };

    CHECK_FALSE(conflicted(id));
    CHECK(commands.conflicts(QStringLiteral("device.back"), QStringLiteral("F11")) ==
          QStringList{QStringLiteral("Full screen")});
    CHECK(commands.conflicts(QStringLiteral("settings.search"), QStringLiteral("F11")).isEmpty());
    CHECK(commands.conflicts(id, QStringLiteral("Ctrl+K")) == QStringList{QStringLiteral("Command palette")});

    CHECK(commands.setShortcut(QStringLiteral("settings.search"), QStringLiteral("F11")).isEmpty());
    CHECK(commands.match(f11, CommandScope::Hub) == QStringLiteral("settings.search"));
    CHECK(commands.match(f11, CommandScope::Mirror) == id);
    CHECK_FALSE(conflicted(id));

    CHECK(commands.setShortcut(QStringLiteral("device.back"), QStringLiteral("F11"))
          == QStringList{QStringLiteral("Full screen"), QStringLiteral("Search settings")});
    CHECK(commands.match(f11, CommandScope::Mirror) == QStringLiteral("device.back"));
    CHECK(commands.match(f11, CommandScope::Hub) == QStringLiteral("device.back"));
    CHECK(commands.shortcutText(id).isEmpty());

    commands.resetShortcut(id);
    CHECK(commands.shortcutText(id).isEmpty());
    CHECK(conflicted(id));
    commands.resetAllShortcuts();
    CHECK_FALSE(commands.customized());
    CHECK(commands.shortcutText(id) == QStringLiteral("F11"));
    CHECK(commands.match(f11, CommandScope::Mirror) == id);
    CHECK(commands.match(f11, CommandScope::Hub).isEmpty());
}

TEST_CASE("R12: restoring every default shortcut can be undone, and the user's shortcuts come back")
{
    FakeHost host;
    Commands commands(host);
    gs::app::UndoActions undo;
    REQUIRE(commands.setShortcut(QStringLiteral("settings.search"), QStringLiteral("F11")).isEmpty());
    REQUIRE(commands.customized());

    commands.resetAllShortcuts();
    CHECK_FALSE(commands.customized());
    const QVariantMap latest = undo.latest();
    REQUIRE(latest.value(QStringLiteral("kind")).toString() == QStringLiteral("reset-all-shortcuts"));

    CHECK(undo.undo(latest.value(QStringLiteral("id")).toString()).isEmpty());
    CHECK(commands.customized());
    CHECK(commands.shortcutText(QStringLiteral("settings.search")) == QStringLiteral("F11"));
    CHECK(undo.count() == 0);
}

TEST_CASE("R12: restoring one group of shortcuts restores only that group and can be undone")
{
    FakeHost host;
    Commands commands(host);
    gs::app::UndoActions undo;
    REQUIRE(commands.setShortcut(QStringLiteral("device.fullscreen"), QStringLiteral("Ctrl+Alt+F12")).isEmpty());
    REQUIRE(commands.setShortcut(QStringLiteral("settings.search"), QStringLiteral("F10")).isEmpty());
    CHECK(commands.groupCustomized(true));
    CHECK(commands.groupCustomized(false));

    const QVariantMap restored = commands.resetShortcutGroup(true, QStringLiteral("Mirror window"));
    CHECK(restored.value(QStringLiteral("text")).toString().contains(QStringLiteral("Mirror window")));
    CHECK_FALSE(commands.groupCustomized(true));
    CHECK(commands.groupCustomized(false));
    CHECK(commands.shortcutText(QStringLiteral("device.fullscreen")) == QStringLiteral("F11"));
    CHECK(commands.shortcutText(QStringLiteral("settings.search")) == QStringLiteral("F10"));

    const QString id = restored.value(QStringLiteral("id")).toString();
    REQUIRE_FALSE(id.isEmpty());
    CHECK(undo.undo(id).isEmpty());
    CHECK(commands.shortcutText(QStringLiteral("device.fullscreen")) == QStringLiteral("Ctrl Alt F12"));
    CHECK(commands.shortcutText(QStringLiteral("settings.search")) == QStringLiteral("F10"));
}

TEST_CASE("R12: restoring a group with no changes does nothing and leaves no undo")
{
    FakeHost host;
    Commands commands(host);
    gs::app::UndoActions undo;
    CHECK(commands.resetShortcutGroup(true, QStringLiteral("Mirror window")).isEmpty());
    CHECK(undo.count() == 0);
    CHECK_FALSE(commands.groupCustomized(true));
}

TEST_CASE("R12: restoring every default shortcut returns the entry the notice shows")
{
    FakeHost host;
    Commands commands(host);
    gs::app::UndoActions undo;
    REQUIRE(commands.setShortcut(QStringLiteral("settings.search"), QStringLiteral("F11")).isEmpty());

    const QVariantMap entry = commands.resetAllShortcuts();
    CHECK(entry.value(QStringLiteral("text")).toString().contains(QStringLiteral("shortcuts")));
    CHECK(entry.value(QStringLiteral("id")).toString() == undo.latest().value(QStringLiteral("id")).toString());
    CHECK(undo.latest().value(QStringLiteral("kind")).toString() == QStringLiteral("reset-all-shortcuts"));

    CHECK(commands.resetAllShortcuts().isEmpty());
}

TEST_CASE("R11: taking a shortcut from another command tells which commands lost theirs")
{
    FakeHost host;
    Commands commands(host);
    QStringList told;
    QObject::connect(&commands, &Commands::shortcutsTaken,
                     [&told](const QStringList& titles) { told = titles; });
    CHECK(commands.setShortcut(QStringLiteral("device.back"), QStringLiteral("F11"))
          == QStringList{QStringLiteral("Full screen")});
    CHECK(told == QStringList{QStringLiteral("Full screen")});
    CHECK(commands.shortcutText(QStringLiteral("device.fullscreen")).isEmpty());
    told.clear();
    CHECK(commands.setShortcut(QStringLiteral("device.back"), QStringLiteral("Alt+B")).isEmpty());
    CHECK(told.isEmpty());
}

TEST_CASE("volume steps stop at the ends and wait while muted")
{
    FakeHost host;
    DeviceFacts& phone = host.add(QStringLiteral("B"));
    phone.connected = true;
    phone.audio = true;
    phone.volume = 0.95;
    Commands commands(host);

    CHECK(commands.trigger(QStringLiteral("device.volumeUp"), QStringLiteral("B")));
    host.list.front().volume = 0.05;
    CHECK(commands.trigger(QStringLiteral("device.volumeDown"), QStringLiteral("B")));
    host.list.front().muted = true;
    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.volumeUp"), QStringLiteral("B")));
    host.list.front().audio = false;
    host.list.front().muted = false;
    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.mute"), QStringLiteral("B")));
    CHECK(host.calls == QStringList{QStringLiteral("volume B 1.0"), QStringLiteral("volume B 0.0")});
}

TEST_CASE("choice commands check the variant in effect")
{
    FakeHost host;
    DeviceFacts& phone = host.add(QStringLiteral("A"));
    phone.canConnect = true;
    phone.transport = 1;
    phone.rotationControl = false;
    Commands commands(host);

    CHECK(commands.isChecked(QStringLiteral("device.transport.wifi"), QStringLiteral("A")));
    CHECK_FALSE(commands.isChecked(QStringLiteral("device.transport.adb"), QStringLiteral("A")));
    CHECK(commands.trigger(QStringLiteral("device.transport.adb"), QStringLiteral("A")));
    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.orientation.portrait"), QStringLiteral("A")));
    host.list.front().rotationControl = true;
    host.list.front().orientation = 2;
    CHECK(commands.isChecked(QStringLiteral("device.orientation.landscape"), QStringLiteral("A")));
    CHECK(commands.trigger(QStringLiteral("device.orientation.portrait"), QStringLiteral("A")));
    const Command* portrait = commands.table().find(u"device.orientation.portrait");
    REQUIRE(portrait != nullptr);
    CHECK(portrait->group == QStringLiteral("device.orientation"));
    CHECK(host.calls == QStringList{QStringLiteral("transport A 0"), QStringLiteral("orientation A 1")});
}

TEST_CASE("ADR-0107: the connection method commands are off for capture cards and touch boxes")
{
    FakeHost host;
    host.add(QStringLiteral("A")).canConnect = true;
    DeviceFacts& capture = host.add(QStringLiteral("capture-1a2b3c4d"));
    capture.canConnect = true;
    capture.transportChoice = false;
    capture.deviceId = QStringLiteral("capture-1a2b3c4d");
    const QString box = QStringLiteral("box:alice.box/boxes/desk");
    DeviceFacts& board = host.add(box);
    board.canConnect = true;
    board.transportChoice = false;
    Commands commands(host);

    for (const QString& id : {QStringLiteral("device.transport.adb"), QStringLiteral("device.transport.wifi"),
                              QStringLiteral("device.transport.auto")}) {
        CAPTURE(id.toStdString());
        CHECK(commands.isEnabled(id, QStringLiteral("A")));
        CHECK_FALSE(commands.isEnabled(id, QStringLiteral("capture-1a2b3c4d")));
        CHECK_FALSE(commands.trigger(id, QStringLiteral("capture-1a2b3c4d")));
        CHECK_FALSE(commands.isEnabled(id, box));
        CHECK_FALSE(commands.trigger(id, box));
    }
    CHECK(commands.isEnabled(QStringLiteral("device.mirror"), QStringLiteral("capture-1a2b3c4d")));
    CHECK(commands.isEnabled(QStringLiteral("device.mirror"), box));
    CHECK(commands.isEnabled(QStringLiteral("device.settings"), QStringLiteral("capture-1a2b3c4d")));
    CHECK(host.calls.isEmpty());
    CHECK(DeviceFacts{}.transportChoice);
}

TEST_CASE("commands the interface carries out are requested with their target")
{
    FakeHost host;
    host.add(QStringLiteral("A")).deviceId = QStringLiteral("aid:1");
    host.add(QStringLiteral("10.0.0.2:5555")).wireless = true;
    Commands commands(host);
    QStringList requests;
    QObject::connect(&commands, &Commands::uiRequested, &commands,
                     [&requests](const QString& id, const QString& target) { requests.append(id + u' ' + target); });

    CHECK(commands.trigger(QStringLiteral("device.settings"), QStringLiteral("A")));
    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.settings"), QStringLiteral("10.0.0.2:5555")));
    CHECK(commands.trigger(QStringLiteral("hub.settings")));
    CHECK(commands.trigger(QStringLiteral("settings.search")));
    CHECK(commands.trigger(QStringLiteral("device.endWireless"), QStringLiteral("10.0.0.2:5555")));
    CHECK_FALSE(commands.isEnabled(QStringLiteral("adb.retry")));
    host.retry = true;
    CHECK(commands.trigger(QStringLiteral("adb.retry")));
    CHECK(requests == QStringList{QStringLiteral("device.settings A"), QStringLiteral("hub.settings "),
                                  QStringLiteral("settings.search ")});
    CHECK(host.calls == QStringList{QStringLiteral("end 10.0.0.2:5555"), QStringLiteral("retry")});
}

TEST_CASE("2026-11-14: a phone on USB can be switched to network debugging, which also opens the wireless section")
{
    FakeHost host;
    DeviceFacts& usb = host.add(QStringLiteral("R58M123ABC"));
    usb.name = QStringLiteral("Redmi K80");
    usb.usbDebugging = true;
    host.add(QStringLiteral("10.0.0.2:5555")).wireless = true;
    Commands commands(host);
    QStringList requests;
    QObject::connect(&commands, &Commands::uiRequested, &commands,
                     [&requests](const QString& id, const QString& target) { requests.append(id + u' ' + target); });

    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.network"), QStringLiteral("10.0.0.2:5555")));
    CHECK(commands.isEnabled(QStringLiteral("device.network"), QStringLiteral("R58M123ABC")));
    CHECK(commands.trigger(QStringLiteral("device.network"), QStringLiteral("R58M123ABC")));
    CHECK(host.calls == QStringList{QStringLiteral("network R58M123ABC Redmi K80")});
    CHECK(requests == QStringList{QStringLiteral("device.network R58M123ABC")});
    CHECK_FALSE(DeviceFacts{}.usbDebugging);
}

TEST_CASE("without a picture the key editor still opens and recording does not; the extensions page can be asked for "
          "one extension's panel (ADR-0105)")
{
    FakeHost host;
    const QString box = QStringLiteral("box:alice.box/boxes/desk");
    DeviceFacts& board = host.add(box);
    board.connected = true;
    board.hasProfile = true;
    board.noPicture = true;
    Commands commands(host);
    QStringList requests;
    QObject::connect(&commands, &Commands::uiRequested, &commands,
                     [&requests](const QString& id, const QString& target) { requests.append(id + u' ' + target); });

    CHECK(commands.isEnabled(QStringLiteral("device.editKeymap"), box));
    CHECK_FALSE(commands.isEnabled(QStringLiteral("mirror.record"), box));
    CHECK(commands.trigger(QStringLiteral("device.editKeymap"), box));
    CHECK(host.calls == QStringList{QStringLiteral("editing box:alice.box/boxes/desk 1")});

    CHECK(commands.trigger(QStringLiteral("hub.extensions"), QStringLiteral("alice.box")));
    CHECK(commands.trigger(QStringLiteral("hub.extensions")));
    CHECK(requests == QStringList{QStringLiteral("hub.extensions alice.box"), QStringLiteral("hub.extensions ")});
}

TEST_CASE("ADR-0112: there is no ESP32 settings command any more; a touch box's settings are on its card")
{
    FakeHost host;
    Commands commands(host);
    CHECK(commands.table().find(u"esp32.settings") == nullptr);
    CHECK_FALSE(commands.isEnabled(QStringLiteral("esp32.settings")));
    CHECK_FALSE(commands.trigger(QStringLiteral("esp32.settings")));
}

TEST_CASE("the grid needs two phones mirroring and tiling one; the interface carries both out (ADR-0096)")
{
    FakeHost host;
    host.add(QStringLiteral("A")).connected = true;
    host.add(QStringLiteral("B"));
    Commands commands(host);
    QStringList requests;
    QObject::connect(&commands, &Commands::uiRequested, &commands,
                     [&requests](const QString& id, const QString& target) { requests.append(id + u' ' + target); });

    CHECK_FALSE(commands.isEnabled(QStringLiteral("devices.grid")));
    CHECK_FALSE(commands.trigger(QStringLiteral("devices.grid")));
    CHECK(commands.isEnabled(QStringLiteral("devices.tile")));
    host.list[1].connected = true;
    CHECK(commands.isEnabled(QStringLiteral("devices.grid")));
    CHECK(commands.trigger(QStringLiteral("devices.grid")));
    CHECK(commands.trigger(QStringLiteral("devices.tile"), QStringLiteral("A")));
    CHECK(requests == QStringList{QStringLiteral("devices.grid "), QStringLiteral("devices.tile ")});
    CHECK(host.calls.isEmpty());
    CHECK(commands.title(QStringLiteral("devices.grid")) == QStringLiteral("View all phones in a grid"));
    CHECK(commands.title(QStringLiteral("devices.tile")) == QStringLiteral("Tile all mirror windows"));
    CHECK(commands.shortcutText(QStringLiteral("devices.grid")).isEmpty());
    CHECK(commands.shortcutText(QStringLiteral("devices.tile")).isEmpty());
    const Command* grid = commands.table().find(u"devices.grid");
    REQUIRE(grid != nullptr);
    CHECK(grid->scope == CommandScope::Global);
    CHECK(grid->target == gs::app::CommandTarget::None);
    host.list.clear();
    CHECK_FALSE(commands.isEnabled(QStringLiteral("devices.tile")));
    CHECK_FALSE(commands.isEnabled(QStringLiteral("devices.grid")));
}

TEST_CASE("the apps page opens for a phone whose server lists apps")
{
    FakeHost host;
    host.add(QStringLiteral("A")).connected = true;
    DeviceFacts& listing = host.add(QStringLiteral("B"));
    listing.connected = true;
    listing.apps = true;
    Commands commands(host);
    QStringList requests;
    QObject::connect(&commands, &Commands::uiRequested, &commands,
                     [&requests](const QString& id, const QString& target) { requests.append(id + u' ' + target); });

    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.apps"), QStringLiteral("A")));
    CHECK_FALSE(commands.trigger(QStringLiteral("device.apps"), QStringLiteral("A")));
    CHECK(commands.isEnabled(QStringLiteral("device.apps"), QStringLiteral("B")));
    CHECK(commands.trigger(QStringLiteral("device.apps"), QStringLiteral("B")));
    CHECK(commands.title(QStringLiteral("device.apps"), QStringLiteral("B")) == QStringLiteral("Apps"));
    CHECK(requests == QStringList{QStringLiteral("device.apps B")});
}

TEST_CASE("R10: the Apps command for the mirror window needs a phone whose server lists apps")
{
    FakeHost host;
    host.add(QStringLiteral("A")).connected = true;
    DeviceFacts& listing = host.add(QStringLiteral("B"));
    listing.connected = true;
    listing.apps = true;
    Commands commands(host);
    QStringList requests;
    QObject::connect(&commands, &Commands::uiRequested, &commands,
                     [&requests](const QString& id, const QString& target) { requests.append(id + u' ' + target); });

    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.appsHere"), QStringLiteral("A")));
    CHECK_FALSE(commands.trigger(QStringLiteral("device.appsHere"), QStringLiteral("A")));
    CHECK(commands.isEnabled(QStringLiteral("device.appsHere"), QStringLiteral("B")));
    CHECK(commands.trigger(QStringLiteral("device.appsHere"), QStringLiteral("B")));
    CHECK(commands.title(QStringLiteral("device.appsHere"), QStringLiteral("B")) == QStringLiteral("Apps"));
    CHECK(requests == QStringList{QStringLiteral("device.appsHere B")});
}

TEST_CASE("the files page opens for a phone online in adb, mirrored or not")
{
    FakeHost host;
    host.add(QStringLiteral("A")).connected = true;
    host.add(QStringLiteral("B")).files = true;
    Commands commands(host);
    QStringList requests;
    QObject::connect(&commands, &Commands::uiRequested, &commands,
                     [&requests](const QString& id, const QString& target) { requests.append(id + u' ' + target); });

    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.files"), QStringLiteral("A")));
    CHECK_FALSE(commands.trigger(QStringLiteral("device.files"), QStringLiteral("A")));
    CHECK(commands.isEnabled(QStringLiteral("device.files"), QStringLiteral("B")));
    CHECK(commands.trigger(QStringLiteral("device.files"), QStringLiteral("B")));
    CHECK(commands.title(QStringLiteral("device.files"), QStringLiteral("B")) == QStringLiteral("Files"));
    CHECK(commands.icon(QStringLiteral("device.files")) == QStringLiteral("folder-open"));
    CHECK(requests == QStringList{QStringLiteral("device.files B")});
}

TEST_CASE("R10: the apps page opens for a phone online in adb even when nothing is mirrored")
{
    FakeHost host;
    host.add(QStringLiteral("A")).connected = true;
    DeviceFacts& phone = host.add(QStringLiteral("B"));
    phone.files = true;
    Commands commands(host);
    QStringList requests;
    QObject::connect(&commands, &Commands::uiRequested, &commands,
                     [&requests](const QString& id, const QString& target) { requests.append(id + u' ' + target); });

    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.apps"), QStringLiteral("A")));
    CHECK(commands.isEnabled(QStringLiteral("device.apps"), QStringLiteral("B")));
    CHECK(commands.trigger(QStringLiteral("device.apps"), QStringLiteral("B")));
    CHECK(commands.icon(QStringLiteral("device.apps")) == QStringLiteral("layout-grid"));
    CHECK(requests == QStringList{QStringLiteral("device.apps B")});
    CHECK_FALSE(commands.isEnabled(QStringLiteral("device.appsHere"), QStringLiteral("B")));
}

TEST_CASE("the current device is the last one acted on, else the only one mirroring, else the only one listed")
{
    FakeHost host;
    Commands commands(host);
    CHECK(commands.currentDevice().isEmpty());

    host.add(QStringLiteral("A"));
    CHECK(commands.currentDevice() == QStringLiteral("A"));
    host.add(QStringLiteral("B"));
    CHECK(commands.currentDevice().isEmpty());
    CHECK_FALSE(commands.trigger(QStringLiteral("device.mirror")));

    host.list[1].connected = true;
    CHECK(commands.currentDevice() == QStringLiteral("B"));
    CHECK(commands.trigger(QStringLiteral("device.back")));

    host.list[0].canConnect = true;
    int changes = 0;
    QObject::connect(&commands, &Commands::stateChanged, &commands, [&changes] { ++changes; });
    CHECK(commands.trigger(QStringLiteral("device.mirror"), QStringLiteral("A")));
    CHECK(changes == 1);
    CHECK(commands.currentDevice() == QStringLiteral("A"));

    host.list.erase(host.list.begin());
    CHECK(commands.currentDevice() == QStringLiteral("B"));
    CHECK(host.calls == QStringList{QStringLiteral("key B 4"), QStringLiteral("connect A")});
}

TEST_CASE("shortcuts read as their keys")
{
    FakeHost host;
    const Commands commands(host);
    CHECK(commands.shortcutText(QStringLiteral("settings.search")) == QStringLiteral("Ctrl F"));
    CHECK(commands.shortcutText(QStringLiteral("device.mute")).isEmpty());
    CHECK(Commands::keyText(QKeyCombination(Qt::ControlModifier | Qt::ShiftModifier, Qt::Key_S)) ==
          QStringLiteral("Ctrl Shift S"));
    CHECK(Commands::keyText(QKeyCombination(Qt::AltModifier, Qt::Key_F4)) == QStringLiteral("Alt F4"));
    CHECK(Commands::keyText(QKeyCombination()).isEmpty());
}

TEST_CASE("a changed shortcut replaces the default, an emptied one removes it, and unreadable ones are kept unused")
{
    FakeHost host;
    Commands commands(host);
    ShortcutMap stored{{"untouched", "yes"}};
    commands.setShortcutStore([&stored](const ShortcutMap& shortcuts) { stored = shortcuts; });

    commands.applyUserShortcuts({{"device.mute", "Ctrl+M"},
                                 {"settings.search", ""},
                                 {"device.missing", "F1"},
                                 {"device.home", "Ctrl+X, Ctrl+C"},
                                 {"device.back", "nonsense"}});
    CHECK(commands.shortcutText(QStringLiteral("device.mute")) == QStringLiteral("Ctrl M"));
    CHECK(commands.shortcutText(QStringLiteral("settings.search")).isEmpty());
    CHECK(commands.shortcutText(QStringLiteral("device.home")).isEmpty());
    CHECK(stored == ShortcutMap{{"untouched", "yes"}});

    CHECK(commands.setShortcut(QStringLiteral("device.back"), QStringLiteral("Alt+B")).isEmpty());
    CHECK(stored == ShortcutMap{{"device.back", "Alt+B"},
                                {"device.home", "Ctrl+X, Ctrl+C"},
                                {"device.missing", "F1"},
                                {"device.mute", "Ctrl+M"},
                                {"settings.search", ""}});
    CHECK(commands.shortcutText(QStringLiteral("device.back")) == QStringLiteral("Alt B"));
    CHECK(commands.setShortcut(QStringLiteral("device.back"), QStringLiteral("Ctrl+X, Ctrl+C")).isEmpty());
    CHECK(commands.setShortcut(QStringLiteral("device.back"), QStringLiteral("Shift")).isEmpty());
    CHECK(commands.setShortcut(QStringLiteral("device.nothing"), QStringLiteral("F2")).isEmpty());

    CHECK(commands.setShortcut(QStringLiteral("settings.search"), QStringLiteral("Ctrl+F")).isEmpty());
    CHECK_FALSE(stored.contains("settings.search"));
    CHECK(commands.setShortcut(QStringLiteral("device.back"), QString()).isEmpty());
    CHECK_FALSE(stored.contains("device.back"));
    commands.resetShortcut(QStringLiteral("device.mute"));
    CHECK(commands.shortcutText(QStringLiteral("device.mute")).isEmpty());
    CHECK(commands.setShortcut(QStringLiteral("settings.search"), QString()).isEmpty());
    CHECK(stored ==
          ShortcutMap{{"device.home", "Ctrl+X, Ctrl+C"}, {"device.missing", "F1"}, {"settings.search", ""}});
    commands.resetAllShortcuts();
    CHECK(stored == ShortcutMap{{"device.missing", "F1"}});
    CHECK(commands.shortcutText(QStringLiteral("settings.search")) == QStringLiteral("Ctrl F"));
}

TEST_CASE("shortcuts read from the file that repeat the default, or empty a command without one, change nothing")
{
    FakeHost host;
    Commands commands(host);
    ShortcutMap stored;
    commands.setShortcutStore([&stored](const ShortcutMap& shortcuts) { stored = shortcuts; });
    commands.applyUserShortcuts({{"settings.search", "Ctrl+F"}, {"device.mute", ""}, {"device.home", "Ctrl+H"}});
    const auto custom = [&commands](const char* id) {
        const std::vector<gs::app::ShortcutInfo> list = commands.shortcutList();
        const auto found = std::ranges::find(list, QString::fromLatin1(id), &gs::app::ShortcutInfo::id);
        return found != list.end() && found->custom;
    };
    CHECK_FALSE(custom("settings.search"));
    CHECK_FALSE(custom("device.mute"));
    CHECK(custom("device.home"));
    CHECK(commands.customized());
    CHECK(commands.setShortcut(QStringLiteral("device.back"), QStringLiteral("Alt+B")).isEmpty());
    CHECK(stored == ShortcutMap{{"device.back", "Alt+B"}, {"device.home", "Ctrl+H"}});
    commands.resetAllShortcuts();
    CHECK_FALSE(commands.customized());
}

TEST_CASE("keys show as one cap each, names of several words included, and keys without Ctrl, Alt or Win are plain")
{
    CHECK(Commands::keyCaps(QKeyCombination(Qt::ControlModifier, Qt::Key_VolumeUp)) ==
          QStringList{QStringLiteral("Ctrl"), QStringLiteral("Volume Up")});
    CHECK(Commands::keyCaps(QKeyCombination(Qt::AltModifier | Qt::ShiftModifier, Qt::Key_Left)) ==
          QStringList{QStringLiteral("Alt"), QStringLiteral("Shift"), QStringLiteral(u"←")});
    CHECK(Commands::keyCaps(QKeyCombination(Qt::Key_Space)) == QStringList{QStringLiteral("Space")});
    CHECK(Commands::keyCaps(QKeyCombination()).isEmpty());
    CHECK(Commands::keyText(QKeyCombination(Qt::MetaModifier, Qt::Key_PageUp)) == QStringLiteral("Win PgUp"));
    CHECK(Commands::plain(QKeyCombination(Qt::Key_Space)));
    CHECK(Commands::plain(QKeyCombination(Qt::ShiftModifier, Qt::Key_D)));
    CHECK_FALSE(Commands::plain(QKeyCombination(Qt::ControlModifier, Qt::Key_D)));
    CHECK_FALSE(Commands::plain(QKeyCombination(Qt::MetaModifier, Qt::Key_Return)));
    CHECK_FALSE(Commands::plain(QKeyCombination(Qt::Key_F5)));
    CHECK_FALSE(Commands::plain(QKeyCombination(Qt::Key_VolumeUp)));
    CHECK_FALSE(Commands::plain(QKeyCombination()));
}

TEST_CASE("R10: the middle, back and forward mouse buttons are shortcuts that store, show and conflict like keys")
{
    const QKeyCombination back = Commands::parseKeys(QStringLiteral("Ctrl+MouseBack"));
    CHECK(back.keyboardModifiers() == Qt::ControlModifier);
    CHECK(Commands::portableKeys(back) == QStringLiteral("Ctrl+MouseBack"));
    CHECK(Commands::keyCaps(back) == QStringList{QStringLiteral("Ctrl"), QStringLiteral("Back button")});
    CHECK(Commands::portableKeys(Commands::parseKeys(QStringLiteral("MouseMiddle"))) == QStringLiteral("MouseMiddle"));
    CHECK(Commands::portableKeys(Commands::parseKeys(QStringLiteral("Alt+Shift+MouseForward"))) ==
          QStringLiteral("Alt+Shift+MouseForward"));
    CHECK(Commands::portableKeys(Commands::parseKeys(QStringLiteral("Ctrl+MouseLeft"))).isEmpty());
    CHECK(Commands::portableKeys(Commands::parseKeys(QStringLiteral("+MouseBack"))).isEmpty());
    CHECK_FALSE(Commands::plain(Commands::parseKeys(QStringLiteral("MouseMiddle"))));

    FakeHost host;
    Commands commands(host);
    commands.applyUserShortcuts({{"device.back", "Ctrl+MouseBack"}});
    CHECK(commands.shortcutText(QStringLiteral("device.back")) == QStringLiteral("Ctrl Back button"));
    CHECK(commands.conflicts(QStringLiteral("device.mute"), QStringLiteral("Ctrl+MouseBack")) ==
          QStringList{QStringLiteral("Back")});
    CHECK(commands.match(back, gs::app::CommandScope::Mirror) == QStringLiteral("device.back"));
    CHECK(commands.match(Commands::parseKeys(QStringLiteral("MouseBack")), gs::app::CommandScope::Mirror).isEmpty());
}

TEST_CASE("the shortcut list updates a changed row in place and narrows to what the settings search found")
{
    FakeHost host;
    Commands commands(host);
    gs::app::ShortcutModel device;
    device.setDevice(true);
    gs::app::ShortcutModel hub;
    int resets = 0;
    int changes = 0;
    QObject::connect(&hub, &QAbstractItemModel::modelReset, &hub, [&resets] { ++resets; });
    QObject::connect(&hub, &QAbstractItemModel::dataChanged, &hub, [&changes] { ++changes; });
    const auto rowOf = [](const gs::app::ShortcutModel& model, const char* id) {
        for (int row = 0; row < model.rowCount(); ++row) {
            if (model.data(model.index(row), gs::app::ShortcutModel::CommandIdRole).toString() == QLatin1StringView(id)) {
                return row;
            }
        }
        return -1;
    };
    CHECK(rowOf(device, "device.mute") >= 0);
    CHECK(rowOf(device, "settings.search") < 0);
    const int search = rowOf(hub, "settings.search");
    REQUIRE(search >= 0);
    const QModelIndex at = hub.index(search);
    CHECK(hub.data(at, gs::app::ShortcutModel::KeysRole).toStringList() ==
          QStringList{QStringLiteral("Ctrl"), QStringLiteral("F")});
    CHECK(hub.data(at, gs::app::ShortcutModel::DefaultPortableRole).toString() == QStringLiteral("Ctrl+F"));
    CHECK(hub.data(at, gs::app::ShortcutModel::DefaultTextRole).toString() == QStringLiteral("Ctrl F"));

    CHECK(commands.setShortcut(QStringLiteral("settings.search"), QStringLiteral("F3")).isEmpty());
    CHECK(resets == 0);
    CHECK(changes == 1);
    CHECK(hub.data(at, gs::app::ShortcutModel::KeysRole).toStringList() == QStringList{QStringLiteral("F3")});
    CHECK(hub.data(at, gs::app::ShortcutModel::CustomRole).toBool());

    hub.setFiltered(true);
    hub.setHits({{QStringLiteral("shortcuts.settings.search"), true}});
    CHECK(hub.count() == 1);
    hub.setHits({{QStringLiteral("shortcuts"), true}});
    CHECK(hub.count() > 1);
    hub.setFiltered(false);
    CHECK(rowOf(hub, "settings.search") == search);
}

TEST_CASE("the settings search finds shortcuts by their command and by the section's own words")
{
    FakeHost host;
    const Commands commands(host);
    gs::app::SettingsCatalog catalog;
    catalog.setQuery(QStringLiteral("mute"));
    CHECK(catalog.hits().contains(QStringLiteral("shortcuts.device.mute")));
    CHECK(catalog.pageHits().value(QStringLiteral("shortcuts")).toInt() >= 1);
    catalog.setQuery(QStringLiteral("hotkey"));
    CHECK(catalog.hits().contains(QStringLiteral("shortcuts")));
    catalog.setQuery(QStringLiteral("theme"));
    CHECK(catalog.pageHits().value(QStringLiteral("shortcuts")).toInt() == 0);
}

TEST_CASE("a key in use goes to the user's choice over a default, else to the earlier command, where scopes overlap")
{
    FakeHost host;
    Commands commands(host);
    const QKeyCombination ctrlF(Qt::ControlModifier, Qt::Key_F);
    const QKeyCombination ctrlM(Qt::ControlModifier, Qt::Key_M);
    const auto conflicted = [&commands](const QString& id) {
        const std::vector<gs::app::ShortcutInfo> list = commands.shortcutList();
        const auto entry = std::ranges::find(list, id, &gs::app::ShortcutInfo::id);
        return entry != list.end() && entry->conflicted;
    };

    CHECK(commands.match(ctrlF, CommandScope::Hub) == QStringLiteral("settings.search"));
    CHECK(commands.match(ctrlF, CommandScope::Mirror).isEmpty());
    CHECK(commands.match(QKeyCombination(Qt::Key_F), CommandScope::Hub).isEmpty());

    commands.applyUserShortcuts({{"device.mute", "Ctrl+F"}});
    CHECK(commands.match(ctrlF, CommandScope::Hub) == QStringLiteral("device.mute"));
    CHECK(commands.match(ctrlF, CommandScope::Mirror) == QStringLiteral("device.mute"));
    CHECK(commands.shortcutText(QStringLiteral("settings.search")).isEmpty());
    CHECK(conflicted(QStringLiteral("settings.search")));
    CHECK_FALSE(conflicted(QStringLiteral("device.mute")));

    commands.applyUserShortcuts({{"device.mute", "Ctrl+M"}, {"device.home", "Ctrl+M"}});
    CHECK(commands.match(ctrlM, CommandScope::Mirror) == QStringLiteral("device.mute"));
    CHECK(conflicted(QStringLiteral("device.home")));
    CHECK(commands.match(ctrlF, CommandScope::Hub) == QStringLiteral("settings.search"));
    CHECK(commands.conflicts(QStringLiteral("device.back"), QStringLiteral("Ctrl+M")) ==
          QStringList{QStringLiteral("Mute"), QStringLiteral("Home")});
    CHECK(commands.conflicts(QStringLiteral("device.back"), QStringLiteral("Ctrl+B")).isEmpty());

    CHECK(commands.setShortcut(QStringLiteral("device.back"), QStringLiteral("Ctrl+M")) ==
          QStringList{QStringLiteral("Mute"), QStringLiteral("Home")});
    CHECK(commands.match(ctrlM, CommandScope::Mirror) == QStringLiteral("device.back"));
    CHECK(commands.shortcutText(QStringLiteral("device.mute")).isEmpty());
    CHECK_FALSE(conflicted(QStringLiteral("device.home")));
    CHECK(commands.shortcutText(QStringLiteral("device.home")).isEmpty());
}

TEST_CASE("pressed keys read as the key that carries the label, without the keypad flag or lone modifiers")
{
    const QKeyEvent shifted(QEvent::KeyPress, Qt::Key_Exclam, Qt::ControlModifier | Qt::ShiftModifier, 0x02, '1', 0);
    CHECK(Commands::keysOf(shifted) == QKeyCombination(Qt::ControlModifier | Qt::ShiftModifier, Qt::Key_1));
    const QKeyEvent letter(QEvent::KeyPress, Qt::Key_K, Qt::ControlModifier, 0x25, 'K', 0);
    CHECK(Commands::keysOf(letter) == QKeyCombination(Qt::ControlModifier, Qt::Key_K));
    const QKeyEvent keypad(QEvent::KeyPress, Qt::Key_5, Qt::KeypadModifier, 0x4c, 0x65, 0);
    CHECK(Commands::keysOf(keypad) == QKeyCombination(Qt::Key_5));
    const QKeyEvent shift(QEvent::KeyPress, Qt::Key_Shift, Qt::ShiftModifier, 0x2a, 0x10, 0);
    CHECK(Commands::keysOf(shift) == QKeyCombination());
    CHECK(Commands::parseKeys(QStringLiteral("Ctrl+Shift+S")) ==
          QKeyCombination(Qt::ControlModifier | Qt::ShiftModifier, Qt::Key_S));
    CHECK(Commands::portableKeys(QKeyCombination(Qt::AltModifier, Qt::Key_F4)) == QStringLiteral("Alt+F4"));
    CHECK(Commands::portableKeys(QKeyCombination()).isEmpty());
}

TEST_CASE("the notification shade commands need a phone with the server, have no default keys and ask for their "
          "panel (ADR-0105)")
{
    FakeHost host;
    host.add(QStringLiteral("A")).connected = true;
    DeviceFacts& phone = host.add(QStringLiteral("B"));
    phone.connected = true;
    phone.systemPanel = true;
    Commands commands(host);
    const QString notifications = QStringLiteral("device.notifications");
    const QString quickSettings = QStringLiteral("device.quickSettings");
    const QString collapse = QStringLiteral("device.collapsePanels");

    for (const QString& id : {notifications, quickSettings, collapse}) {
        const Command* command = commands.table().find(id);
        REQUIRE(command != nullptr);
        CHECK(command->target == gs::app::CommandTarget::Device);
        CHECK(command->shortcut == QKeyCombination());
        CHECK(commands.shortcutText(id).isEmpty());
        CHECK_FALSE(commands.isEnabled(id, QStringLiteral("A")));
        CHECK_FALSE(commands.trigger(id, QStringLiteral("A")));
        CHECK(commands.isEnabled(id, QStringLiteral("B")));
    }
    CHECK(commands.title(notifications, QStringLiteral("B")) == QStringLiteral("Pull down the notification shade"));
    CHECK(commands.title(quickSettings, QStringLiteral("B")) == QStringLiteral("Quick settings"));
    CHECK(commands.title(collapse, QStringLiteral("B")) == QStringLiteral("Close the notification shade"));
    CHECK(commands.icon(notifications) == QStringLiteral("shade-open"));
    CHECK(commands.icon(quickSettings) == QStringLiteral("shade-tiles"));
    CHECK(commands.icon(collapse) == QStringLiteral("shade-close"));

    CHECK(commands.trigger(notifications, QStringLiteral("B")));
    CHECK(commands.trigger(quickSettings, QStringLiteral("B")));
    CHECK(commands.trigger(collapse, QStringLiteral("B")));
    CHECK(host.calls ==
          QStringList{QStringLiteral("panel B 0"), QStringLiteral("panel B 1"), QStringLiteral("panel B 2")});

    host.list.back().systemPanel = false;
    CHECK_FALSE(commands.isEnabled(notifications, QStringLiteral("B")));
    CHECK_FALSE(commands.trigger(collapse, QStringLiteral("B")));
    CHECK(host.calls.size() == 3);
}

TEST_CASE("R10: a screenshot needs a phone whose server can take one, and the restart commands need adb")
{
    FakeHost host;
    host.add(QStringLiteral("A")).reboot = true;
    DeviceFacts& phone = host.add(QStringLiteral("B"));
    phone.connected = true;
    phone.screenshot = true;
    Commands commands(host);
    const QString shot = QStringLiteral("device.screenshot");
    const QString copy = QStringLiteral("device.screenshotCopy");
    for (const QString& id : {shot, copy}) {
        const Command* command = commands.table().find(id);
        REQUIRE(command != nullptr);
        CHECK(command->scope == CommandScope::Mirror);
        CHECK(command->target == gs::app::CommandTarget::Device);
        CHECK(command->shortcut == QKeyCombination());
        CHECK_FALSE(commands.isEnabled(id, QStringLiteral("A")));
        CHECK(commands.isEnabled(id, QStringLiteral("B")));
    }
    CHECK(commands.title(shot, QStringLiteral("B")) == QStringLiteral("Save a screenshot"));
    CHECK(commands.icon(shot) == QStringLiteral("image"));
    CHECK(commands.title(copy, QStringLiteral("B")) == QStringLiteral("Copy a screenshot"));
    CHECK(commands.icon(copy) == QStringLiteral("copy"));
    CHECK(commands.trigger(shot, QStringLiteral("B")));
    CHECK(commands.trigger(copy, QStringLiteral("B")));
    host.list.back().screenshot = false;
    CHECK_FALSE(commands.trigger(shot, QStringLiteral("B")));

    for (const QString& id : {QStringLiteral("device.reboot"), QStringLiteral("device.rebootRecovery"),
                              QStringLiteral("device.rebootBootloader")}) {
        const Command* command = commands.table().find(id);
        REQUIRE(command != nullptr);
        CHECK(command->target == gs::app::CommandTarget::Device);
        CHECK(command->shortcut == QKeyCombination());
        CHECK_FALSE(commands.isEnabled(id, QStringLiteral("B")));
        CHECK(commands.isEnabled(id, QStringLiteral("A")));
        CHECK(commands.trigger(id, QStringLiteral("A")));
    }
    CHECK(commands.title(QStringLiteral("device.reboot")) == QStringLiteral("Restart the phone"));
    CHECK(commands.title(QStringLiteral("device.rebootRecovery")) == QStringLiteral("Restart into recovery"));
    CHECK(commands.title(QStringLiteral("device.rebootBootloader")) == QStringLiteral("Restart into the bootloader"));
    CHECK(host.calls == QStringList{QStringLiteral("shot B"), QStringLiteral("shotcopy B"),
                                    QStringLiteral("reboot A 0"), QStringLiteral("reboot A 1"),
                                    QStringLiteral("reboot A 2")});
}

TEST_CASE("R12: the shortcut list narrows to assigned shortcuts and to a search of their titles")
{
    FakeHost host;
    Commands commands(host);
    gs::app::ShortcutModel hub;
    const auto rowOf = [](const gs::app::ShortcutModel& model, const char* id) {
        for (int row = 0; row < model.rowCount(); ++row) {
            if (model.data(model.index(row), gs::app::ShortcutModel::CommandIdRole).toString() == QLatin1StringView(id)) {
                return row;
            }
        }
        return -1;
    };

    REQUIRE(rowOf(hub, "settings.search") >= 0);
    REQUIRE(rowOf(hub, "hub.settings") >= 0);
    REQUIRE(rowOf(hub, "app.commandPalette") >= 0);
    CHECK(hub.assignedOnly() == false);
    CHECK(hub.query().isEmpty());

    hub.setAssignedOnly(true);
    CHECK(hub.assignedOnly());
    CHECK(rowOf(hub, "settings.search") >= 0);
    CHECK(rowOf(hub, "app.commandPalette") >= 0);
    CHECK(rowOf(hub, "hub.settings") < 0);
    CHECK(rowOf(hub, "app.guide") < 0);

    hub.setQuery(QStringLiteral("search"));
    CHECK(hub.query() == QStringLiteral("search"));
    CHECK(rowOf(hub, "settings.search") >= 0);
    CHECK(rowOf(hub, "app.commandPalette") < 0);
    CHECK(rowOf(hub, "app.assistant") < 0);

    hub.setQuery(QStringLiteral("  OPEN SETTINGS  "));
    CHECK(hub.query() == QStringLiteral("OPEN SETTINGS"));
    CHECK(rowOf(hub, "hub.settings") < 0);
    CHECK(rowOf(hub, "settings.search") < 0);

    hub.setAssignedOnly(false);
    CHECK(rowOf(hub, "hub.settings") >= 0);
    CHECK(rowOf(hub, "settings.search") < 0);

    hub.setQuery(QString());
    CHECK(rowOf(hub, "settings.search") >= 0);
    CHECK(rowOf(hub, "hub.settings") >= 0);

    hub.setFiltered(true);
    hub.setHits({{QStringLiteral("shortcuts.settings.search"), true}});
    CHECK(hub.count() == 1);
    hub.setAssignedOnly(true);
    CHECK(hub.count() == 1);
    hub.setQuery(QStringLiteral("command"));
    CHECK(hub.count() == 0);
    hub.setQuery(QString());
    CHECK(hub.count() == 1);
}
