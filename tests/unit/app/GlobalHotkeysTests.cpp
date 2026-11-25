#include "GlobalHotkeys.h"

#include "AppSettings.h"
#include "Commands.h"

#include <doctest/doctest.h>

#include <QCoreApplication>
#include <QString>
#include <QStringList>

#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using gs::app::AppSettings;
using gs::app::Commands;
using gs::app::DeviceFacts;
using gs::app::GlobalHotkeys;
using gs::app::hotkeyMouseButton;
using gs::app::hotkeyVirtualKey;

namespace {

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
    char m_name[6] = "tests";
    int m_argc = 1;
    std::array<char*, 2> m_argv{m_name, nullptr};
    std::unique_ptr<QCoreApplication> m_app;
};

class TemporaryDirectory
{
public:
    TemporaryDirectory()
        : m_path(std::filesystem::temp_directory_path() /
                 ("gs-global-hotkeys-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) +
                  "-" + std::to_string(s_next++)))
    {
        std::filesystem::create_directories(m_path);
    }
    ~TemporaryDirectory()
    {
        std::error_code ignored;
        std::filesystem::remove_all(m_path, ignored);
    }
    TemporaryDirectory(const TemporaryDirectory&) = delete;
    TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;

    [[nodiscard]] const std::filesystem::path& path() const { return m_path; }

private:
    static inline std::atomic<int> s_next = 0;
    std::filesystem::path m_path;
};

class FakeHost final : public gs::app::DeviceCommandHost
{
public:
    std::vector<DeviceFacts> list;
    QStringList calls;

    [[nodiscard]] std::vector<DeviceFacts> devices() const override { return list; }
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
    void pressKey(const QString&, int) override {}
    void setDiagnostics(const QString&, bool) override {}
    void setFullScreen(const QString&, bool) override {}
    void setMini(const QString&, bool) override {}
    void setEditing(const QString&, bool) override {}
    void editorAction(const QString&, const QString&) override {}
    void setMeasuringLatency(const QString&, bool) override {}
    void toggleToolbar(const QString&) override {}
    void setKeymap(const QString& serial, bool on) override
    {
        calls.append(QStringLiteral("keymap %1 %2").arg(serial).arg(on ? 1 : 0));
    }
    void setCameraLocked(const QString&, bool) override {}
    void setKeyHints(const QString&, bool) override {}
    void stepProfile(const QString&, int) override {}
    void endWireless(const QString&) override {}
};

DeviceFacts mirroringPhone()
{
    DeviceFacts facts;
    facts.serial = QStringLiteral("phone-1");
    facts.name = QStringLiteral("Phone");
    facts.connected = true;
    facts.keymap = false;
    facts.hasProfile = true;
    return facts;
}

int callsFor(const FakeHost& host, const QString& prefix)
{
    return static_cast<int>(std::ranges::count_if(host.calls, [&prefix](const QString& call) {
        return call.startsWith(prefix);
    }));
}

}

TEST_CASE("R12: only the four commands the user may make global are taken as global shortcuts")
{
    CHECK(GlobalHotkeys::mayBeGlobal(QStringLiteral("mirror.record")));
    CHECK(GlobalHotkeys::mayBeGlobal(QStringLiteral("device.keymap")));
    CHECK(GlobalHotkeys::mayBeGlobal(QStringLiteral("device.profile.next")));
    CHECK(GlobalHotkeys::mayBeGlobal(QStringLiteral("app.mainWindow")));
    CHECK_FALSE(GlobalHotkeys::mayBeGlobal(QStringLiteral("device.screenshot")));
    CHECK_FALSE(GlobalHotkeys::mayBeGlobal(QString()));
}

TEST_CASE("R12: a Qt key reaches Windows as its own virtual key, not as the value of the Qt enum")
{
    CHECK(hotkeyVirtualKey(Qt::Key_A, Qt::NoModifier) == 'A');
    CHECK(hotkeyVirtualKey(Qt::Key_7, Qt::NoModifier) == '7');
    CHECK(hotkeyVirtualKey(Qt::Key_F1, Qt::NoModifier) == VK_F1);
    CHECK(hotkeyVirtualKey(Qt::Key_F9, Qt::NoModifier) == VK_F9);
    CHECK(hotkeyVirtualKey(Qt::Key_F24, Qt::NoModifier) == VK_F24);
    CHECK_FALSE(hotkeyVirtualKey(Qt::Key_F25, Qt::NoModifier).has_value());
    CHECK(hotkeyVirtualKey(Qt::Key_Left, Qt::NoModifier) == VK_LEFT);
    CHECK(hotkeyVirtualKey(Qt::Key_PageDown, Qt::NoModifier) == VK_NEXT);
    CHECK(hotkeyVirtualKey(Qt::Key_Delete, Qt::NoModifier) == VK_DELETE);
    CHECK(hotkeyVirtualKey(Qt::Key_Escape, Qt::NoModifier) == VK_ESCAPE);
    CHECK(hotkeyVirtualKey(Qt::Key_Space, Qt::NoModifier) == VK_SPACE);
    CHECK(hotkeyVirtualKey(Qt::Key_Backspace, Qt::NoModifier) == VK_BACK);

    const std::optional<std::uint32_t> bracket = hotkeyVirtualKey(Qt::Key_BracketLeft, Qt::NoModifier);
    REQUIRE(bracket.has_value());
    CHECK(*bracket != VK_LWIN);
    CHECK(*bracket == static_cast<std::uint32_t>(VkKeyScanW(L'[') & 0xFF));
    const std::optional<std::uint32_t> minus = hotkeyVirtualKey(Qt::Key_Minus, Qt::NoModifier);
    REQUIRE(minus.has_value());
    CHECK(*minus != VK_INSERT);
    CHECK(*minus == static_cast<std::uint32_t>(VkKeyScanW(L'-') & 0xFF));
    const std::optional<std::uint32_t> comma = hotkeyVirtualKey(Qt::Key_Comma, Qt::NoModifier);
    REQUIRE(comma.has_value());
    CHECK(*comma != VK_SNAPSHOT);
    CHECK(*comma == static_cast<std::uint32_t>(VkKeyScanW(L',') & 0xFF));

    CHECK(hotkeyVirtualKey(Qt::Key_5, Qt::KeypadModifier) == VK_NUMPAD5);
    CHECK(hotkeyVirtualKey(Qt::Key_Plus, Qt::KeypadModifier) == VK_ADD);
    CHECK(hotkeyVirtualKey(Qt::Key_Slash, Qt::KeypadModifier) == VK_DIVIDE);
    CHECK(hotkeyVirtualKey(Qt::Key_Asterisk, Qt::KeypadModifier) == VK_MULTIPLY);
    CHECK(hotkeyVirtualKey(Qt::Key_Period, Qt::KeypadModifier) == VK_DECIMAL);
}

TEST_CASE("R12: a mouse button of a shortcut is recognised so that it is refused as a global shortcut")
{
    const Qt::Key middle = Commands::parseKeys(QStringLiteral("MouseMiddle")).key();
    const Qt::Key back = Commands::parseKeys(QStringLiteral("MouseBack")).key();
    const Qt::Key forward = Commands::parseKeys(QStringLiteral("MouseForward")).key();
    CHECK(hotkeyMouseButton(middle));
    CHECK(hotkeyMouseButton(forward));
    CHECK_FALSE(hotkeyMouseButton(Qt::Key_A));
    CHECK_FALSE(hotkeyVirtualKey(back, Qt::NoModifier).has_value());
}

TEST_CASE("R12: a command made global is registered with its own shortcut, and unregistered when it stops being global")
{
    const Application application;
    const TemporaryDirectory directory;
    AppSettings settings(directory.path());
    FakeHost host;
    host.list.push_back(mirroringPhone());
    Commands commands(host);
    GlobalHotkeys hotkeys;
    hotkeys.setCommands(&commands);
    CHECK(hotkeys.registeredCount() == 0);

    static_cast<void>(commands.setShortcut(QStringLiteral("mirror.record"), QStringLiteral("Ctrl+Alt+F9")));
    hotkeys.setGlobal(QStringLiteral("mirror.record"), true);
    CHECK(hotkeys.isGlobal(QStringLiteral("mirror.record")));
    CHECK(hotkeys.registeredCount() == 1);
    CHECK(hotkeys.registeredKeyOf(QStringLiteral("mirror.record")) == VK_F9);
    CHECK(hotkeys.problemOf(QStringLiteral("mirror.record")).isEmpty());

    hotkeys.setGlobal(QStringLiteral("mirror.record"), false);
    CHECK_FALSE(hotkeys.isGlobal(QStringLiteral("mirror.record")));
    CHECK(hotkeys.registeredCount() == 0);

    hotkeys.setGlobal(QStringLiteral("device.screenshot"), true);
    CHECK_FALSE(hotkeys.isGlobal(QStringLiteral("device.screenshot")));
    CHECK(hotkeys.registeredCount() == 0);
}

TEST_CASE("R12: changing a command's shortcut moves its global registration with it, without the settings page")
{
    const Application application;
    const TemporaryDirectory directory;
    AppSettings settings(directory.path());
    FakeHost host;
    host.list.push_back(mirroringPhone());
    Commands commands(host);
    GlobalHotkeys hotkeys;
    hotkeys.setCommands(&commands);

    static_cast<void>(commands.setShortcut(QStringLiteral("device.keymap"), QStringLiteral("Ctrl+Alt+F8")));
    hotkeys.setGlobal(QStringLiteral("device.keymap"), true);
    REQUIRE(hotkeys.registeredKeyOf(QStringLiteral("device.keymap")) == VK_F8);

    static_cast<void>(commands.setShortcut(QStringLiteral("device.keymap"), QStringLiteral("Ctrl+Alt+F7")));
    CHECK(hotkeys.registeredKeyOf(QStringLiteral("device.keymap")) == VK_F7);
    CHECK(hotkeys.registeredCount() == 1);
}

TEST_CASE("R12: a key another program already holds is refused with that reason, and the row is clean once nothing "
          "holds it")
{
    const Application application;
    const TemporaryDirectory directory;
    AppSettings settings(directory.path());
    FakeHost host;
    host.list.push_back(mirroringPhone());
    Commands commands(host);
    GlobalHotkeys hotkeys;
    hotkeys.setCommands(&commands);

    static_cast<void>(commands.setShortcut(QStringLiteral("mirror.record"), QStringLiteral("Ctrl+Alt+F6")));
    REQUIRE(RegisterHotKey(nullptr, 0x7F02, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_F6) != FALSE);
    hotkeys.setGlobal(QStringLiteral("mirror.record"), true);
    CHECK(hotkeys.registeredCount() == 0);
    CHECK(hotkeys.problemOf(QStringLiteral("mirror.record")) ==
          QStringLiteral("Another program is already using these keys"));

    UnregisterHotKey(nullptr, 0x7F02);
    hotkeys.setGlobal(QStringLiteral("mirror.record"), false);
    hotkeys.setGlobal(QStringLiteral("mirror.record"), true);
    CHECK(hotkeys.registeredCount() == 1);
    CHECK(hotkeys.problemOf(QStringLiteral("mirror.record")).isEmpty());
    hotkeys.setGlobal(QStringLiteral("mirror.record"), false);
}

TEST_CASE("R12: a mouse button as the command's shortcut keeps its row saying that it cannot be global")
{
    const Application application;
    const TemporaryDirectory directory;
    AppSettings settings(directory.path());
    FakeHost host;
    host.list.push_back(mirroringPhone());
    Commands commands(host);
    GlobalHotkeys hotkeys;
    hotkeys.setCommands(&commands);

    static_cast<void>(commands.setShortcut(QStringLiteral("device.profile.next"), QStringLiteral("Ctrl+MouseBack")));
    hotkeys.setGlobal(QStringLiteral("device.profile.next"), true);
    CHECK(hotkeys.registeredCount() == 0);
    CHECK(hotkeys.problemOf(QStringLiteral("device.profile.next")) ==
          QStringLiteral("Mouse buttons cannot be global shortcuts"));
    hotkeys.setGlobal(QStringLiteral("device.profile.next"), false);
}

TEST_CASE("R12: one key press reaches the command once, and a hotkey id this program did not register is left alone")
{
    const Application application;
    const TemporaryDirectory directory;
    AppSettings settings(directory.path());
    FakeHost host;
    host.list.push_back(mirroringPhone());
    Commands commands(host);
    GlobalHotkeys hotkeys;
    hotkeys.setCommands(&commands);

    static_cast<void>(commands.setShortcut(QStringLiteral("device.keymap"), QStringLiteral("Ctrl+Alt+F5")));
    hotkeys.setGlobal(QStringLiteral("device.keymap"), true);
    REQUIRE(hotkeys.registeredCount() == 1);
    const std::optional<int> id = hotkeys.registeredIdOf(QStringLiteral("device.keymap"));
    REQUIRE(id.has_value());

    MSG press{};
    press.message = WM_HOTKEY;
    press.wParam = static_cast<WPARAM>(*id);
    CHECK(hotkeys.handleMessage(&press));
    CHECK(callsFor(host, QStringLiteral("keymap")) == 1);

    MSG again{};
    again.message = WM_HOTKEY;
    again.wParam = static_cast<WPARAM>(*id);
    CHECK(hotkeys.handleMessage(&again));
    CHECK(callsFor(host, QStringLiteral("keymap")) == 2);

    MSG other{};
    other.message = WM_HOTKEY;
    other.wParam = 0x7FFF;
    CHECK_FALSE(hotkeys.handleMessage(&other));

    MSG notAKey{};
    notAKey.message = WM_MOUSEMOVE;
    CHECK_FALSE(hotkeys.handleMessage(&notAKey));
    CHECK(callsFor(host, QStringLiteral("keymap")) == 2);
    hotkeys.setGlobal(QStringLiteral("device.keymap"), false);
}
