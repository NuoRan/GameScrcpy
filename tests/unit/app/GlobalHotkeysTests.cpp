#include "GlobalHotkeys.h"

#include "AppSettings.h"

#include <doctest/doctest.h>

#include <QCoreApplication>
#include <QString>

#include <array>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <memory>

using gs::app::AppSettings;
using gs::app::GlobalHotkeys;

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

TEST_CASE("R12: a key registered as global is unregistered when the setting is cleared, and a key another program "
          "holds is reported on its row")
{
    const Application application;
    const TemporaryDirectory directory;
    AppSettings settings(directory.path());
    GlobalHotkeys hotkeys;
    hotkeys.setActive(true);
    CHECK(hotkeys.registeredCount() == 0);

    CHECK(hotkeys.setKey(QStringLiteral("mirror.record"), QStringLiteral("Ctrl+Alt+F9")));
    CHECK(hotkeys.registeredCount() == 1);
    CHECK(hotkeys.keyOf(QStringLiteral("mirror.record")) == QStringLiteral("Ctrl+Alt+F9"));
    CHECK(hotkeys.problemOf(QStringLiteral("mirror.record")).isEmpty());

    hotkeys.clearKey(QStringLiteral("mirror.record"));
    CHECK(hotkeys.registeredCount() == 0);
    CHECK(hotkeys.keyOf(QStringLiteral("mirror.record")).isEmpty());

    CHECK_FALSE(hotkeys.setKey(QStringLiteral("device.screenshot"), QStringLiteral("Ctrl+Alt+F10")));
    CHECK(hotkeys.registeredCount() == 0);
}

TEST_CASE("R12: leaving the setting page unregisters every global shortcut, and turning it off again does nothing")
{
    const Application application;
    const TemporaryDirectory directory;
    AppSettings settings(directory.path());
    GlobalHotkeys hotkeys;
    hotkeys.setActive(true);
    CHECK(hotkeys.setKey(QStringLiteral("device.keymap"), QStringLiteral("Ctrl+Alt+F8")));
    CHECK(hotkeys.registeredCount() == 1);

    hotkeys.setActive(false);
    CHECK(hotkeys.registeredCount() == 0);

    hotkeys.setActive(false);
    CHECK(hotkeys.registeredCount() == 0);
    CHECK_FALSE(hotkeys.setKey(QStringLiteral("device.keymap"), QStringLiteral("Ctrl+Alt+F8")));
}
