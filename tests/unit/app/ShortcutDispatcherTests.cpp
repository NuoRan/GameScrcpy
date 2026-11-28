#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include "Commands.h"
#include "DeviceCommands.h"
#include "KeyCapture.h"
#include "ShortcutDispatcher.h"

#include <QFocusEvent>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QStringList>
#include <QTest>
#include <QVariant>
#include <QWheelEvent>

#include <algorithm>
#include <memory>
#include <optional>
#include <vector>

using gs::app::Commands;
using gs::app::DeviceFacts;
using gs::app::ShortcutDispatcher;

namespace {

class FakeHost final : public gs::app::DeviceCommandHost
{
public:
    std::vector<DeviceFacts> list;
    std::vector<gs::app::EditorFacts> sessions;
    QStringList calls;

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
    [[nodiscard]] bool canRetryAdb() const override { return false; }

    void retryAdb() override {}
    void connectDevice(const QString&) override {}
    void disconnectDevice(const QString&) override {}
    void showWindow(const QString&) override {}
    void setTransport(const QString&, int) override {}
    void setMuted(const QString&, bool) override {}
    void setVolume(const QString&, double) override {}
    void setScreenOff(const QString&, bool) override {}
    void setOrientation(const QString&, int) override {}
    void pressKey(const QString& serial, int keycode) override
    {
        calls.append(QStringLiteral("key %1 %2").arg(serial).arg(keycode));
    }
    void setDiagnostics(const QString&, bool) override {}
    void setFullScreen(const QString& serial, bool on) override
    {
        calls.append(QStringLiteral("fullscreen %1 %2").arg(serial).arg(on ? 1 : 0));
    }
    void setMini(const QString&, bool) override {}
    void setEditing(const QString&, bool) override {}
    void editorAction(const QString& serial, const QString& action) override
    {
        calls.append(QStringLiteral("editor %1 %2").arg(serial, action));
    }
    void setMeasuringLatency(const QString&, bool) override {}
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
    void setKeyHints(const QString&, bool) override {}
    void stepProfile(const QString&, int) override {}
    void endWireless(const QString&) override {}
};

constexpr char kWindow[] = R"(
import QtQuick
import QtQuick.Templates as T

Window {
    id: root

    width: 400
    height: 300
    visible: true

    property string log

    Item {
        objectName: "probe"
        width: 100
        height: 20
        focus: true
        Keys.onPressed: event => root.log += "press " + event.key + (event.isAutoRepeat ? " repeat" : "") + ";"
        Keys.onReleased: event => root.log += "release " + event.key + ";"
    }

    TextInput {
        objectName: "field"
        y: 30
        width: 100
        height: 20
    }

    MouseArea {
        y: 200
        width: 400
        height: 100
        acceptedButtons: Qt.AllButtons
        onPressed: mouse => root.log += "mouse " + mouse.button + ";"
    }

    T.ComboBox {
        objectName: "list"
        y: 60
        width: 100
        height: 20
        model: ["one", "two"]
        popup: T.Popup {
            width: 100
            height: 60
        }
    }

    T.Popup {
        objectName: "dialog"
        modal: true
        width: 50
        height: 50
    }

    T.Popup {
        objectName: "toast"
        width: 50
        height: 20
    }

    T.Popup {
        objectName: "focusPopup"
        width: 100
        height: 40

        Item {
            objectName: "popupProbe"
            anchors.fill: parent
            focus: true
            Keys.onPressed: event => root.log += "popup " + event.key + ";"
        }
    }
}
)";

struct Fixture {
    FakeHost host;
    Commands commands{host};
    std::optional<QString> mirror;
    std::optional<QString> editor;
    ShortcutDispatcher dispatcher{commands, [this](const QQuickWindow&) {
                                      ShortcutDispatcher::WindowTarget target;
                                      if (mirror.has_value()) {
                                          target.scope = gs::app::CommandScope::Mirror;
                                          target.device = *mirror;
                                          target.editor = gs::app::mirrorEditorKey(*mirror);
                                          target.mirror = true;
                                      } else if (editor.has_value()) {
                                          target.scope = gs::app::CommandScope::Editor;
                                          target.editor = gs::app::windowEditorKey(*editor);
                                      }
                                      return target;
                                  }};
    QQmlEngine engine;
    std::unique_ptr<QQuickWindow> window;
    QStringList requests;

    Fixture()
    {
        QObject::connect(&commands, &Commands::uiRequested, &commands,
                         [this](const QString& id, const QString&) { requests.append(id); });
        QQmlComponent component(&engine);
        component.setData(kWindow, QUrl());
        window.reset(qobject_cast<QQuickWindow*>(component.create()));
        REQUIRE_MESSAGE(window != nullptr, component.errorString().toStdString());
        window->requestActivate();
        REQUIRE(QTest::qWaitForWindowActive(window.get()));
        qApp->installEventFilter(&dispatcher);
    }

    ~Fixture() { qApp->removeEventFilter(&dispatcher); }

    QQuickItem* item(const char* name) const { return window->findChild<QQuickItem*>(name); }
    QObject* popup(const char* name) const { return window->findChild<QObject*>(name); }

    void key(QEvent::Type type, Qt::Key key, Qt::KeyboardModifiers modifiers, const QString& text = {},
             bool repeat = false)
    {
        QKeyEvent event(type, key, modifiers, text, repeat);
        QCoreApplication::sendEvent(window.get(), &event);
    }

    void press(Qt::Key key, Qt::KeyboardModifiers modifiers = Qt::NoModifier, const QString& text = {})
    {
        this->key(QEvent::KeyPress, key, modifiers, text);
    }

    void mouse(QEvent::Type type, Qt::MouseButton button, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
    {
        const QPointF at(50, 250);
        const Qt::MouseButtons held = type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::MouseButtons(button);
        QMouseEvent event(type, at, at, window->mapToGlobal(at), button, held, modifiers);
        QCoreApplication::sendEvent(window.get(), &event);
    }

    void click(Qt::MouseButton button, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
    {
        mouse(QEvent::MouseButtonPress, button, modifiers);
        mouse(QEvent::MouseButtonRelease, button, modifiers);
    }

    QStringList log() const { return window->property("log").toString().split(u';', Qt::SkipEmptyParts); }
};

}

TEST_CASE("a shortcut runs once and takes its press, repeats and release away from the focused item")
{
    Fixture fixture;
    fixture.key(QEvent::KeyPress, Qt::Key_F, Qt::ControlModifier);
    fixture.key(QEvent::KeyPress, Qt::Key_F, Qt::ControlModifier, {}, true);
    fixture.key(QEvent::KeyRelease, Qt::Key_F, Qt::ControlModifier);
    CHECK(fixture.requests == QStringList{QStringLiteral("settings.search")});
    CHECK(fixture.log().isEmpty());

    fixture.key(QEvent::KeyPress, Qt::Key_F, Qt::NoModifier, QStringLiteral("f"));
    fixture.key(QEvent::KeyRelease, Qt::Key_F, Qt::NoModifier, QStringLiteral("f"));
    CHECK(fixture.log() == QStringList{QStringLiteral("press 70"), QStringLiteral("release 70")});
}

TEST_CASE("a key whose command cannot run reaches the focused item with its repeats and release")
{
    Fixture fixture;
    fixture.commands.applyUserShortcuts({{"device.back", "Ctrl+B"}});
    fixture.key(QEvent::KeyPress, Qt::Key_B, Qt::ControlModifier);
    fixture.key(QEvent::KeyPress, Qt::Key_B, Qt::ControlModifier, {}, true);
    fixture.key(QEvent::KeyRelease, Qt::Key_B, Qt::ControlModifier);
    CHECK(fixture.host.calls.isEmpty());
    CHECK(fixture.log() == QStringList{QStringLiteral("press 66"), QStringLiteral("press 66 repeat"),
                                       QStringLiteral("release 66")});
}

TEST_CASE("a text box keeps the keys it types, characters typed with AltGr included")
{
    Fixture fixture;
    fixture.commands.applyUserShortcuts({{"hub.devices", "Ctrl+Alt+Q"}, {"hub.profiles", "D"}});
    QQuickItem* field = fixture.item("field");
    REQUIRE(field != nullptr);
    field->forceActiveFocus();
    REQUIRE(field->hasActiveFocus());

    fixture.press(Qt::Key_Q, Qt::ControlModifier | Qt::AltModifier, QStringLiteral("@"));
    fixture.press(Qt::Key_D, Qt::NoModifier, QStringLiteral("d"));
    CHECK(fixture.requests.isEmpty());
    CHECK(field->property("text").toString() == QStringLiteral("@d"));

    fixture.press(Qt::Key_Q, Qt::ControlModifier | Qt::AltModifier);
    CHECK(fixture.requests == QStringList{QStringLiteral("hub.devices")});
}

TEST_CASE("an open list, a modal popup or focus inside a popup holds shortcuts back; a passing toast does not")
{
    Fixture fixture;
    QQuickItem* list = fixture.item("list");
    REQUIRE(list != nullptr);
    list->forceActiveFocus();
    auto* dropdown = list->property("popup").value<QObject*>();
    REQUIRE(dropdown != nullptr);
    QMetaObject::invokeMethod(dropdown, "open");
    REQUIRE(dropdown->property("visible").toBool());
    fixture.press(Qt::Key_F, Qt::ControlModifier);
    CHECK(fixture.requests.isEmpty());
    QMetaObject::invokeMethod(dropdown, "close");
    REQUIRE_FALSE(dropdown->property("visible").toBool());
    fixture.press(Qt::Key_F, Qt::ControlModifier);
    CHECK(fixture.requests.size() == 1);

    fixture.item("probe")->forceActiveFocus();
    QObject* dialog = fixture.popup("dialog");
    REQUIRE(dialog != nullptr);
    QMetaObject::invokeMethod(dialog, "open");
    fixture.press(Qt::Key_F, Qt::ControlModifier);
    CHECK(fixture.requests.size() == 1);
    QMetaObject::invokeMethod(dialog, "close");

    QObject* toast = fixture.popup("toast");
    REQUIRE(toast != nullptr);
    QMetaObject::invokeMethod(toast, "open");
    REQUIRE(toast->property("visible").toBool());
    fixture.press(Qt::Key_F, Qt::ControlModifier);
    CHECK(fixture.requests.size() == 2);
}

TEST_CASE("R11: a popup holds shortcuts back because it says it is open, not because its items have a Qt class name")
{
    Fixture fixture;
    QQuickItem* list = fixture.item("list");
    REQUIRE(list != nullptr);
    auto* dropdown = list->property("popup").value<QObject*>();
    REQUIRE(dropdown != nullptr);
    QMetaObject::invokeMethod(dropdown, "open");
    CHECK(dropdown->property("opened").toBool());
    list->forceActiveFocus();
    fixture.press(Qt::Key_F, Qt::ControlModifier);
    CHECK(fixture.requests.isEmpty());
    QMetaObject::invokeMethod(dropdown, "close");

    QObject* dialog = fixture.popup("dialog");
    REQUIRE(dialog != nullptr);
    QMetaObject::invokeMethod(dialog, "open");
    CHECK(dialog->property("opened").toBool());
    QQuickItem* probe = fixture.item("probe");
    REQUIRE(probe != nullptr);
    probe->forceActiveFocus();
    fixture.press(Qt::Key_F, Qt::ControlModifier);
    CHECK(fixture.requests.isEmpty());
    QMetaObject::invokeMethod(dialog, "close");
    CHECK_FALSE(dialog->property("opened").toBool());
    fixture.press(Qt::Key_F, Qt::ControlModifier);
    CHECK(fixture.requests == QStringList{QStringLiteral("settings.search")});
}

TEST_CASE("a mirror window matches its own scope and acts on its device")
{
    Fixture fixture;
    DeviceFacts phone;
    phone.serial = QStringLiteral("A");
    phone.connected = true;
    fixture.host.list.push_back(phone);
    fixture.commands.applyUserShortcuts({{"device.back", "Ctrl+B"}});
    fixture.mirror = QStringLiteral("A");

    fixture.press(Qt::Key_B, Qt::ControlModifier);
    CHECK(fixture.host.calls == QStringList{QStringLiteral("key A 4")});
    fixture.press(Qt::Key_F, Qt::ControlModifier);
    CHECK(fixture.requests.isEmpty());
    CHECK(fixture.log() == QStringList{QStringLiteral("press 70")});
}

TEST_CASE("F11 in a mirror window toggles full screen for that window's device and is a plain key elsewhere")
{
    Fixture fixture;
    DeviceFacts phone;
    phone.connected = true;
    phone.serial = QStringLiteral("A");
    fixture.host.list.push_back(phone);
    phone.serial = QStringLiteral("B");
    fixture.host.list.push_back(phone);
    fixture.mirror = QStringLiteral("B");

    fixture.press(Qt::Key_F11);
    fixture.key(QEvent::KeyRelease, Qt::Key_F11, Qt::NoModifier);
    fixture.host.list.back().fullScreen = true;
    fixture.press(Qt::Key_F11);
    fixture.key(QEvent::KeyRelease, Qt::Key_F11, Qt::NoModifier);
    CHECK(fixture.host.calls == QStringList{QStringLiteral("fullscreen B 1"), QStringLiteral("fullscreen B 0")});
    CHECK(fixture.log().isEmpty());

    fixture.mirror.reset();
    fixture.press(Qt::Key_F11);
    CHECK(fixture.host.calls.size() == 2);
    CHECK(fixture.log() == QStringList{QStringLiteral("press %1").arg(static_cast<int>(Qt::Key_F11))});
}

TEST_CASE("R12: F6 in a mirror window asks its overlay to focus the toolbar, is a plain key elsewhere and gives way to a bound profile key")
{
    Fixture fixture;
    DeviceFacts phone;
    phone.connected = true;
    phone.serial = QStringLiteral("B");
    fixture.host.list.push_back(phone);
    fixture.mirror = QStringLiteral("B");

    fixture.press(Qt::Key_F6);
    fixture.key(QEvent::KeyRelease, Qt::Key_F6, Qt::NoModifier);
    CHECK(fixture.host.calls == QStringList{QStringLiteral("focus B")});
    CHECK(fixture.log().isEmpty());

    fixture.host.calls.clear();
    fixture.dispatcher.setBlocked([](const QString& serial, const QKeyEvent& key) {
        return serial == QStringLiteral("B") && key.key() == Qt::Key_F6;
    });
    fixture.press(Qt::Key_F6);
    fixture.key(QEvent::KeyRelease, Qt::Key_F6, Qt::NoModifier);
    CHECK(fixture.host.calls.isEmpty());
    CHECK(fixture.log() == QStringList{QStringLiteral("press %1").arg(static_cast<int>(Qt::Key_F6)),
                                       QStringLiteral("release %1").arg(static_cast<int>(Qt::Key_F6))});

    fixture.dispatcher.setBlocked({});
    fixture.window->setProperty("log", QString());
    fixture.mirror.reset();
    fixture.press(Qt::Key_F6);
    CHECK(fixture.host.calls.isEmpty());
    CHECK(fixture.log() == QStringList{QStringLiteral("press %1").arg(static_cast<int>(Qt::Key_F6))});
}

TEST_CASE("R10: Escape on a mirror window reaches the window itself before the game, unless a profile or a shortcut claims it")
{
    Fixture fixture;
    DeviceFacts phone;
    phone.connected = true;
    phone.serial = QStringLiteral("B");
    fixture.host.list.push_back(phone);
    fixture.mirror = QStringLiteral("B");
    const QString press = QStringLiteral("press %1").arg(static_cast<int>(Qt::Key_Escape));
    int asked = 0;
    bool handled = true;
    fixture.dispatcher.setEscapeAction([&asked, &handled](QQuickWindow&) {
        ++asked;
        return handled;
    });

    fixture.press(Qt::Key_Escape);
    CHECK(asked == 1);
    CHECK(fixture.log().isEmpty());

    handled = false;
    fixture.press(Qt::Key_Escape);
    CHECK(asked == 2);
    CHECK(fixture.log() == QStringList{press});

    fixture.window->setProperty("log", QString());
    fixture.dispatcher.setBlocked([](const QString& serial, const QKeyEvent& key) {
        return serial == QStringLiteral("B") && key.key() == Qt::Key_Escape;
    });
    fixture.press(Qt::Key_Escape);
    CHECK(asked == 2);
    CHECK(fixture.log() == QStringList{press});

    fixture.window->setProperty("log", QString());
    fixture.dispatcher.setBlocked({});
    fixture.commands.applyUserShortcuts({{"device.back", "Escape"}});
    fixture.press(Qt::Key_Escape);
    CHECK(fixture.host.calls == QStringList{QStringLiteral("key B 4")});
    CHECK(asked == 2);
    CHECK(fixture.log().isEmpty());

    fixture.item("field")->forceActiveFocus();
    fixture.commands.applyUserShortcuts({});
    fixture.press(Qt::Key_Escape);
    CHECK(asked == 2);

    fixture.item("probe")->forceActiveFocus();
    fixture.mirror.reset();
    fixture.press(Qt::Key_Escape);
    CHECK(asked == 2);
    CHECK(fixture.log() == QStringList{press});
}

TEST_CASE("a mirror window passes keys the profile binds on to the window and runs the other shortcuts (ADR-0070)")
{
    Fixture fixture;
    DeviceFacts phone;
    phone.connected = true;
    phone.serial = QStringLiteral("B");
    fixture.host.list.push_back(phone);
    fixture.mirror = QStringLiteral("B");
    fixture.dispatcher.setBlocked([](const QString& serial, const QKeyEvent& key) {
        return serial == QStringLiteral("B") && key.key() == Qt::Key_F11;
    });

    fixture.press(Qt::Key_F11);
    fixture.key(QEvent::KeyRelease, Qt::Key_F11, Qt::NoModifier);
    CHECK(fixture.host.calls.isEmpty());
    CHECK(fixture.log() == QStringList{QStringLiteral("press %1").arg(static_cast<int>(Qt::Key_F11)),
                                       QStringLiteral("release %1").arg(static_cast<int>(Qt::Key_F11))});

    fixture.dispatcher.setBlocked([](const QString&, const QKeyEvent&) { return false; });
    fixture.press(Qt::Key_F11);
    CHECK(fixture.host.calls == QStringList{QStringLiteral("fullscreen B 1")});
}

TEST_CASE("while trying the keys, editor shortcuts reach the window; saving and the Edit/Try switch still work (EDT-008)")
{
    Fixture fixture;
    DeviceFacts phone;
    phone.connected = true;
    phone.serial = QStringLiteral("B");
    phone.editing = true;
    fixture.host.list.push_back(phone);
    gs::app::EditorFacts open;
    open.key = gs::app::mirrorEditorKey(QStringLiteral("B"));
    fixture.host.sessions.push_back(open);
    fixture.mirror = QStringLiteral("B");
    fixture.commands.applyUserShortcuts({{"editor.playtest", "F6"}});

    fixture.press(Qt::Key_Z, Qt::ControlModifier);
    CHECK(fixture.host.calls == QStringList{QStringLiteral("editor mirror/B undo")});
    CHECK(fixture.log().isEmpty());

    fixture.host.sessions.back().trying = true;
    fixture.host.calls.clear();
    fixture.press(Qt::Key_Z, Qt::ControlModifier);
    fixture.press(Qt::Key_Y, Qt::ControlModifier);
    fixture.press(Qt::Key_Delete);
    fixture.press(Qt::Key_D, Qt::ControlModifier);
    fixture.press(Qt::Key_A, Qt::ControlModifier);
    CHECK(fixture.host.calls.isEmpty());
    CHECK(fixture.log().size() == 5);

    fixture.press(Qt::Key_S, Qt::ControlModifier);
    fixture.press(Qt::Key_F6);
    CHECK(fixture.host.calls == QStringList{QStringLiteral("editor mirror/B save"),
                                            QStringLiteral("editor mirror/B edit")});
    CHECK(fixture.log().size() == 5);
}

TEST_CASE("R12: an editor window of its own runs the editing keys on its session, and the hub window leaves them alone")
{
    Fixture fixture;
    gs::app::EditorFacts open;
    open.key = gs::app::windowEditorKey(QStringLiteral("aa"));
    open.selectable = true;
    fixture.host.sessions.push_back(open);

    fixture.editor = QStringLiteral("aa");
    fixture.press(Qt::Key_Delete);
    fixture.press(Qt::Key_D, Qt::ControlModifier);
    CHECK(fixture.host.calls == QStringList{QStringLiteral("editor profile/aa delete"),
                                            QStringLiteral("editor profile/aa duplicate")});
    CHECK(fixture.log().isEmpty());

    fixture.host.sessions.back().selectable = false;
    fixture.host.calls.clear();
    fixture.press(Qt::Key_Delete);
    fixture.press(Qt::Key_D, Qt::ControlModifier);
    CHECK(fixture.host.calls.isEmpty());
    CHECK(fixture.log().size() == 2);

    fixture.host.sessions.back().logic = true;
    fixture.press(Qt::Key_A, Qt::ControlModifier);
    CHECK(fixture.host.calls.isEmpty());
    fixture.host.sessions.back().logic = false;
    fixture.press(Qt::Key_A, Qt::ControlModifier);
    CHECK(fixture.host.calls == QStringList{QStringLiteral("editor profile/aa selectAll")});

    fixture.host.sessions.back().trying = true;
    fixture.host.calls.clear();
    fixture.press(Qt::Key_S, Qt::ControlModifier);
    fixture.press(Qt::Key_Z, Qt::ControlModifier);
    CHECK(fixture.host.calls == QStringList{QStringLiteral("editor profile/aa save")});

    fixture.host.sessions.back().trying = false;
    fixture.press(Qt::Key_Z, Qt::ControlModifier);
    fixture.press(Qt::Key_Y, Qt::ControlModifier);
    CHECK(fixture.host.calls == QStringList{QStringLiteral("editor profile/aa save"),
                                            QStringLiteral("editor profile/aa undo"),
                                            QStringLiteral("editor profile/aa redo")});
    CHECK(fixture.log().size() == 4);
}

TEST_CASE("R12: the editing keys stay out of a window that is neither a mirror nor an editor, and out of a session that is not open")
{
    Fixture fixture;
    gs::app::EditorFacts open;
    open.key = gs::app::mirrorEditorKey(QStringLiteral("B"));
    open.selectable = true;
    fixture.host.sessions.push_back(open);

    fixture.press(Qt::Key_Delete);
    CHECK(fixture.host.calls.isEmpty());
    CHECK(fixture.log().size() == 1);

    fixture.editor = QStringLiteral("missing");
    fixture.press(Qt::Key_Delete);
    CHECK(fixture.host.calls.isEmpty());
    CHECK(fixture.log().size() == 2);

    fixture.editor = QStringLiteral("B");
    fixture.press(Qt::Key_Delete);
    CHECK(fixture.host.calls.isEmpty());
    CHECK(fixture.log().size() == 3);
}

TEST_CASE("F1 asks for the help article of the window it is pressed in and stays with the game when the profile binds it (ADR-0090)")
{
    Fixture fixture;
    QStringList topics;
    QObject::connect(&fixture.commands, &Commands::uiRequested, &fixture.commands,
                     [&topics](const QString& id, const QString& target) {
                         if (id == QStringLiteral("app.help")) {
                             topics.append(target);
                         }
                     });
    fixture.dispatcher.setHelpTopic([&fixture](const QQuickWindow&) {
        return fixture.mirror ? QStringLiteral("mirror-window") : QStringLiteral("scripts");
    });
    DeviceFacts phone;
    phone.connected = true;
    phone.serial = QStringLiteral("B");
    fixture.host.list.push_back(phone);

    fixture.press(Qt::Key_F1);
    fixture.key(QEvent::KeyRelease, Qt::Key_F1, Qt::NoModifier);
    fixture.mirror = QStringLiteral("B");
    fixture.press(Qt::Key_F1);
    fixture.key(QEvent::KeyRelease, Qt::Key_F1, Qt::NoModifier);
    CHECK(topics == QStringList{QStringLiteral("scripts"), QStringLiteral("mirror-window")});
    CHECK(fixture.log().isEmpty());

    fixture.dispatcher.setBlocked([](const QString& serial, const QKeyEvent& key) {
        return serial == QStringLiteral("B") && key.key() == Qt::Key_F1;
    });
    fixture.press(Qt::Key_F1);
    CHECK(topics.size() == 2);
    CHECK(fixture.log() == QStringList{QStringLiteral("press %1").arg(static_cast<int>(Qt::Key_F1))});
}

TEST_CASE("R10: Esc is a shortcut like any other and takes part in conflicts")
{
    Fixture fixture;
    fixture.commands.applyUserShortcuts({{"device.back", "Esc"}, {"device.home", "Ctrl+Esc"}});
    CHECK(fixture.commands.shortcutText(QStringLiteral("device.back")) == QStringLiteral("Esc"));
    CHECK(fixture.commands.shortcutText(QStringLiteral("device.home")) == QStringLiteral("Ctrl Esc"));
    CHECK(fixture.commands.plainKeys(QStringLiteral("Esc")));
    CHECK(fixture.commands.conflicts(QStringLiteral("device.mute"), QStringLiteral("Esc"))
          == QStringList{QStringLiteral("Back")});
    CHECK(fixture.commands.conflicts(QStringLiteral("device.mute"), QStringLiteral("Ctrl+Esc"))
          == QStringList{QStringLiteral("Home")});
}

TEST_CASE("R10: an Esc shortcut runs in a mirror window and gives way to typing, the editor and the other windows")
{
    Fixture fixture;
    DeviceFacts phone;
    phone.connected = true;
    phone.serial = QStringLiteral("A");
    fixture.host.list.push_back(phone);
    fixture.mirror = QStringLiteral("A");
    bool typing = false;
    bool editing = false;
    fixture.dispatcher.setEscapeHeld([&fixture, &typing, &editing](const QQuickWindow&) {
        return !fixture.mirror.has_value() || typing || editing;
    });
    fixture.commands.applyUserShortcuts({{"device.back", "Esc"}});

    fixture.press(Qt::Key_Escape);
    fixture.key(QEvent::KeyRelease, Qt::Key_Escape, Qt::NoModifier);
    CHECK(fixture.host.calls == QStringList{QStringLiteral("key A 4")});
    CHECK(fixture.log().isEmpty());

    typing = true;
    fixture.press(Qt::Key_Escape);
    fixture.key(QEvent::KeyRelease, Qt::Key_Escape, Qt::NoModifier);
    CHECK(fixture.host.calls.size() == 1);
    CHECK(fixture.log() == QStringList{QStringLiteral("press %1").arg(static_cast<int>(Qt::Key_Escape)),
                                       QStringLiteral("release %1").arg(static_cast<int>(Qt::Key_Escape))});

    typing = false;
    editing = true;
    fixture.press(Qt::Key_Escape);
    CHECK(fixture.host.calls.size() == 1);

    editing = false;
    fixture.mirror.reset();
    fixture.press(Qt::Key_Escape);
    CHECK(fixture.host.calls.size() == 1);
    CHECK(fixture.log().size() == 4);
}

TEST_CASE("R10: Escape inside an open menu closes the menu instead of acting on the mirror window")
{
    Fixture fixture;
    DeviceFacts phone;
    phone.connected = true;
    phone.serial = QStringLiteral("B");
    fixture.host.list.push_back(phone);
    fixture.mirror = QStringLiteral("B");
    int asked = 0;
    fixture.dispatcher.setEscapeAction([&asked](QQuickWindow&) {
        ++asked;
        return true;
    });

    fixture.press(Qt::Key_Escape);
    CHECK(asked == 1);

    QObject* popup = fixture.popup("focusPopup");
    REQUIRE(popup != nullptr);
    QMetaObject::invokeMethod(popup, "open");
    REQUIRE(popup->property("visible").toBool());
    QQuickItem* probe = fixture.item("popupProbe");
    REQUIRE(probe != nullptr);
    probe->forceActiveFocus();
    REQUIRE(probe->hasActiveFocus());

    fixture.press(Qt::Key_Escape);
    CHECK(asked == 1);
    CHECK(fixture.log() == QStringList{QStringLiteral("popup %1").arg(static_cast<int>(Qt::Key_Escape))});
}

TEST_CASE("R10: a plain key is recorded when it is released and a key with a modifier when it is pressed")
{
    QQuickWindow window;
    window.resize(200, 120);
    window.show();
    auto* capture = new gs::app::KeyCapture;
    capture->setParentItem(window.contentItem());
    capture->setWidth(180);
    capture->setHeight(40);
    QSignalSpy captured(capture, &gs::app::KeyCapture::captured);

    QKeyEvent press(QEvent::KeyPress, Qt::Key_P, Qt::NoModifier, QStringLiteral("p"));
    QCoreApplication::sendEvent(capture, &press);
    CHECK(captured.count() == 0);
    QKeyEvent control(QEvent::KeyPress, Qt::Key_Control, Qt::ControlModifier);
    QCoreApplication::sendEvent(capture, &control);
    CHECK(captured.count() == 0);
    QKeyEvent release(QEvent::KeyRelease, Qt::Key_P, Qt::ControlModifier, QStringLiteral("p"));
    QCoreApplication::sendEvent(capture, &release);
    REQUIRE(captured.count() == 1);
    CHECK(captured.takeFirst().at(0).toString() == QStringLiteral("Ctrl+P"));

    QKeyEvent chord(QEvent::KeyPress, Qt::Key_K, Qt::ControlModifier);
    QCoreApplication::sendEvent(capture, &chord);
    REQUIRE(captured.count() == 1);
    CHECK(captured.takeFirst().at(0).toString() == QStringLiteral("Ctrl+K"));

    QKeyEvent plain(QEvent::KeyPress, Qt::Key_J, Qt::NoModifier, QStringLiteral("j"));
    QCoreApplication::sendEvent(capture, &plain);
    CHECK(captured.count() == 0);
    QKeyEvent up(QEvent::KeyRelease, Qt::Key_J, Qt::NoModifier, QStringLiteral("j"));
    QCoreApplication::sendEvent(capture, &up);
    REQUIRE(captured.count() == 1);
    CHECK(captured.takeFirst().at(0).toString() == QStringLiteral("J"));
}

TEST_CASE("R10: the key capture box keeps the wheel from scrolling the page while it records")
{
    QQuickWindow window;
    window.resize(200, 120);
    window.show();
    auto* capture = new gs::app::KeyCapture;
    capture->setParentItem(window.contentItem());
    capture->setWidth(180);
    capture->setHeight(40);
    const QPointF at(60, 20);
    QWheelEvent wheel(at, at, QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(capture, &wheel);
    CHECK(wheel.isAccepted());
    capture->setEnabled(false);
    QWheelEvent idle(at, at, QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(capture, &idle);
    CHECK_FALSE(idle.isAccepted());
}

TEST_CASE("R10: KeyCapture records Esc when it is told to and cancels with it otherwise")
{
    QQuickWindow window;
    window.resize(200, 120);
    window.show();
    auto* capture = new gs::app::KeyCapture;
    capture->setParentItem(window.contentItem());
    capture->setWidth(180);
    capture->setHeight(40);
    QSignalSpy captured(capture, &gs::app::KeyCapture::captured);
    QSignalSpy cancelled(capture, &gs::app::KeyCapture::cancelled);
    QSignalSpy cleared(capture, &gs::app::KeyCapture::cleared);

    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QCoreApplication::sendEvent(capture, &escape);
    CHECK(cancelled.count() == 1);
    CHECK(captured.count() == 0);

    capture->setRecordsEscape(true);
    QKeyEvent again(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QCoreApplication::sendEvent(capture, &again);
    CHECK(cancelled.count() == 1);
    CHECK(captured.count() == 0);
    QKeyEvent againUp(QEvent::KeyRelease, Qt::Key_Escape, Qt::NoModifier);
    QCoreApplication::sendEvent(capture, &againUp);
    REQUIRE(captured.count() == 1);
    CHECK(captured.takeFirst().at(0).toString() == QStringLiteral("Esc"));

    QKeyEvent chord(QEvent::KeyPress, Qt::Key_Escape, Qt::ControlModifier);
    QCoreApplication::sendEvent(capture, &chord);
    REQUIRE(captured.count() == 1);
    CHECK(captured.takeFirst().at(0).toString() == QStringLiteral("Ctrl+Esc"));

    capture->setRecordsEscape(false);
    QKeyEvent backspace(QEvent::KeyPress, Qt::Key_Backspace, Qt::NoModifier);
    QCoreApplication::sendEvent(capture, &backspace);
    CHECK(cleared.count() == 1);
    CHECK(captured.count() == 0);

    const qsizetype before = cancelled.count();
    QFocusEvent focusIn(QEvent::FocusIn, Qt::OtherFocusReason);
    QCoreApplication::sendEvent(capture, &focusIn);
    auto click = [&window](QPointF at) {
        QMouseEvent press(QEvent::MouseButtonPress, at, at, at, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&window, &press);
        QMouseEvent release(QEvent::MouseButtonRelease, at, at, at, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&window, &release);
    };
    click(QPointF(10, 100));
    CHECK(cancelled.count() == before + 1);
    click(QPointF(60, 20));
    CHECK(cancelled.count() == before + 1);
    QFocusEvent focusOut(QEvent::FocusOut, Qt::OtherFocusReason);
    QCoreApplication::sendEvent(capture, &focusOut);
    click(QPointF(10, 100));
    CHECK(cancelled.count() == before + 1);
}

TEST_CASE("R10: a mouse button shortcut runs once per press and takes the press, double click and release away")
{
    Fixture fixture;
    DeviceFacts phone;
    phone.connected = true;
    phone.serial = QStringLiteral("A");
    fixture.host.list.push_back(phone);
    fixture.mirror = QStringLiteral("A");
    fixture.commands.applyUserShortcuts({{"device.back", "MouseBack"}, {"device.home", "Ctrl+MouseMiddle"}});

    fixture.click(Qt::BackButton);
    fixture.mouse(QEvent::MouseButtonPress, Qt::BackButton);
    fixture.mouse(QEvent::MouseButtonDblClick, Qt::BackButton);
    fixture.mouse(QEvent::MouseButtonRelease, Qt::BackButton);
    CHECK(fixture.host.calls == QStringList{QStringLiteral("key A 4"), QStringLiteral("key A 4")});
    CHECK(fixture.log().isEmpty());

    fixture.click(Qt::MiddleButton, Qt::ControlModifier);
    CHECK(fixture.host.calls.size() == 3);
    CHECK(fixture.host.calls.back() == QStringLiteral("key A 3"));

    fixture.click(Qt::MiddleButton);
    fixture.click(Qt::ForwardButton);
    fixture.click(Qt::LeftButton);
    CHECK(fixture.host.calls.size() == 3);
    CHECK(fixture.log() == QStringList{QStringLiteral("mouse 4"), QStringLiteral("mouse 16"), QStringLiteral("mouse 1")});
}

TEST_CASE("R10: a mouse button the profile binds, an open modal popup or a recording shortcut box keeps the button")
{
    Fixture fixture;
    DeviceFacts phone;
    phone.connected = true;
    phone.serial = QStringLiteral("A");
    fixture.host.list.push_back(phone);
    fixture.mirror = QStringLiteral("A");
    fixture.commands.applyUserShortcuts({{"device.back", "MouseBack"}});
    fixture.dispatcher.setBlockedButton([](const QString& serial, Qt::MouseButton button) {
        return serial == QStringLiteral("A") && button == Qt::BackButton;
    });
    fixture.click(Qt::BackButton);
    CHECK(fixture.host.calls.isEmpty());
    CHECK(fixture.log() == QStringList{QStringLiteral("mouse 8")});

    fixture.dispatcher.setBlockedButton({});
    QObject* dialog = fixture.popup("dialog");
    REQUIRE(dialog != nullptr);
    QMetaObject::invokeMethod(dialog, "open");
    fixture.click(Qt::BackButton);
    CHECK(fixture.host.calls.isEmpty());
    QMetaObject::invokeMethod(dialog, "close");

    auto* capture = new gs::app::KeyCapture;
    capture->setParentItem(fixture.window->contentItem());
    capture->setWidth(100);
    capture->setHeight(20);
    capture->setRecordsMouse(true);
    capture->forceActiveFocus();
    REQUIRE(capture->hasActiveFocus());
    QSignalSpy captured(capture, &gs::app::KeyCapture::captured);
    fixture.click(Qt::BackButton);
    CHECK(fixture.host.calls.isEmpty());
    REQUIRE(captured.count() == 1);
    CHECK(captured.takeFirst().at(0).toString() == QStringLiteral("MouseBack"));

    capture->setRecordsMouse(false);
    fixture.click(Qt::BackButton);
    CHECK(fixture.host.calls == QStringList{QStringLiteral("key A 4")});
}

TEST_CASE("R10: KeyCapture records the middle, back and forward buttons only when it is told to")
{
    QQuickWindow window;
    window.resize(200, 120);
    window.show();
    auto* capture = new gs::app::KeyCapture;
    capture->setParentItem(window.contentItem());
    capture->setWidth(180);
    capture->setHeight(40);
    QSignalSpy captured(capture, &gs::app::KeyCapture::captured);
    QSignalSpy cancelled(capture, &gs::app::KeyCapture::cancelled);
    QFocusEvent focusIn(QEvent::FocusIn, Qt::OtherFocusReason);
    QCoreApplication::sendEvent(capture, &focusIn);
    auto press = [&window](Qt::MouseButton button, Qt::KeyboardModifiers modifiers, QPointF at) {
        QMouseEvent event(QEvent::MouseButtonPress, at, at, at, button, button, modifiers);
        QCoreApplication::sendEvent(&window, &event);
    };

    press(Qt::BackButton, Qt::NoModifier, QPointF(10, 100));
    CHECK(captured.count() == 0);
    CHECK(cancelled.count() == 1);

    capture->setRecordsMouse(true);
    press(Qt::ForwardButton, Qt::NoModifier, QPointF(10, 100));
    press(Qt::MiddleButton, Qt::ControlModifier, QPointF(60, 20));
    REQUIRE(captured.count() == 2);
    CHECK(captured.at(0).at(0).toString() == QStringLiteral("MouseForward"));
    CHECK(captured.at(1).at(0).toString() == QStringLiteral("Ctrl+MouseMiddle"));
    CHECK(cancelled.count() == 1);

    press(Qt::LeftButton, Qt::NoModifier, QPointF(10, 100));
    CHECK(captured.count() == 2);
    CHECK(cancelled.count() == 2);
}

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    doctest::Context context(argc, argv);
    return context.run();
}
