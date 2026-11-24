#include "AppSettings.h"
#include "TrayMenu.h"

#include <doctest/doctest.h>

#include <QString>
#include <QVariant>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

using gs::app::AppSettings;
using gs::app::closeAction;
using gs::app::closeChoiceFromName;
using gs::app::closeChoiceName;
using gs::app::kMaxTrayPhones;
using gs::app::TrayCommand;
using gs::app::TrayCommandKind;
using gs::app::TrayPhone;
using gs::app::trayCommands;
using gs::app::settings::CloseMainWindow;
using gs::app::settings::load;
using gs::app::settings::Loaded;
using gs::app::settings::save;
using gs::app::settings::Settings;
using namespace Qt::StringLiterals;

namespace {

class TemporaryDirectory
{
public:
    TemporaryDirectory()
        : m_path(std::filesystem::temp_directory_path() /
                 ("gs-tray-menu-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "-" +
                  std::to_string(s_next++)))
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

void writeSettings(const TemporaryDirectory& directory, const std::string& json)
{
    std::ofstream out(directory.path() / "settings.json", std::ios::binary | std::ios::trunc);
    out << json;
}

std::string readSettings(const TemporaryDirectory& directory)
{
    std::ifstream in(directory.path() / "settings.json", std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

TrayPhone phone(int number, bool mirrored)
{
    return {.serial = u"serial-%1"_s.arg(number),
            .name = u"Phone %1"_s.arg(number),
            .mirrored = mirrored};
}

}

TEST_CASE("R10: the tray menu opens the window, then the phones, the tasks and quitting, in that order")
{
    CHECK(trayCommands({}) == std::vector<TrayCommand>{
                                  {.kind = TrayCommandKind::Open},
                                  {.kind = TrayCommandKind::Tasks},
                                  {.kind = TrayCommandKind::Quit},
                              });
    CHECK(trayCommands({phone(1, true)}) == std::vector<TrayCommand>{
                                                {.kind = TrayCommandKind::Open},
                                                {.kind = TrayCommandKind::Phone,
                                                 .serial = u"serial-1"_s,
                                                 .name = u"Phone 1"_s,
                                                 .mirrored = true},
                                                {.kind = TrayCommandKind::Tasks},
                                                {.kind = TrayCommandKind::Quit},
                                            });
}

TEST_CASE("R10: the tray menu lists at most eight phones in the order they came, then offers the rest in the window")
{
    std::vector<TrayPhone> eight;
    for (int number = 1; number <= 8; ++number) {
        eight.push_back(phone(number, number == 3));
    }
    const std::vector<TrayCommand> listed = trayCommands(eight);
    CHECK(listed.size() == 1 + kMaxTrayPhones + 2);
    CHECK(listed[1].serial == u"serial-1"_s);
    CHECK_FALSE(listed[1].mirrored);
    CHECK(listed[3].mirrored);
    CHECK(listed[kMaxTrayPhones].serial == u"serial-8"_s);
    CHECK(std::none_of(listed.begin(), listed.end(),
                       [](const TrayCommand& command) { return command.kind == TrayCommandKind::MorePhones; }));

    eight.push_back(phone(9, false));
    const std::vector<TrayCommand> more = trayCommands(eight);
    CHECK(more.size() == 1 + kMaxTrayPhones + 1 + 2);
    CHECK(more[kMaxTrayPhones].serial == u"serial-8"_s);
    CHECK(more[kMaxTrayPhones + 1].kind == TrayCommandKind::MorePhones);
    CHECK(more[kMaxTrayPhones + 2].kind == TrayCommandKind::Tasks);
    CHECK(more.back().kind == TrayCommandKind::Quit);
    CHECK(std::none_of(more.begin(), more.end(),
                       [](const TrayCommand& command) { return command.serial == u"serial-9"_s; }));
}

TEST_CASE("R10: closing the main window follows the setting, and quits when the notification area is not there")
{
    CHECK(closeAction(CloseMainWindow::Ask, true) == CloseMainWindow::Ask);
    CHECK(closeAction(CloseMainWindow::KeepRunning, true) == CloseMainWindow::KeepRunning);
    CHECK(closeAction(CloseMainWindow::Quit, true) == CloseMainWindow::Quit);
    CHECK(closeAction(CloseMainWindow::Ask, false) == CloseMainWindow::Quit);
    CHECK(closeAction(CloseMainWindow::KeepRunning, false) == CloseMainWindow::Quit);
    CHECK(closeAction(CloseMainWindow::Quit, false) == CloseMainWindow::Quit);
}

TEST_CASE("R11: quitting that a window holds back waits for the windows themselves, not for the last-window rule")
{
    using gs::app::QuitStage;
    using gs::app::quitStageAfter;
    using gs::app::quitsWhenLastWindowCloses;
    using gs::app::quitStageWhenWindowShown;

    CHECK(quitStageAfter(QuitStage::Closing, false) == QuitStage::Running);
    CHECK(quitStageAfter(QuitStage::Closing, true) == QuitStage::WaitingForWindows);
    CHECK(quitStageAfter(QuitStage::WaitingForWindows, true) == QuitStage::WaitingForWindows);
    CHECK(quitStageAfter(QuitStage::Running, true) == QuitStage::Running);

    CHECK(quitsWhenLastWindowCloses(QuitStage::WaitingForWindows));
    CHECK_FALSE(quitsWhenLastWindowCloses(QuitStage::Closing));
    CHECK_FALSE(quitsWhenLastWindowCloses(QuitStage::Running));

    CHECK(quitStageWhenWindowShown(QuitStage::WaitingForWindows) == QuitStage::Running);
    CHECK(quitStageWhenWindowShown(QuitStage::Closing) == QuitStage::Closing);
    CHECK(quitStageWhenWindowShown(QuitStage::Running) == QuitStage::Running);
}

TEST_CASE("R10: the close choice the window asks for is spelled the way the setting stores it")
{
    CHECK(closeChoiceName(CloseMainWindow::Ask) == u"ask"_s);
    CHECK(closeChoiceName(CloseMainWindow::KeepRunning) == u"keepRunning"_s);
    CHECK(closeChoiceName(CloseMainWindow::Quit) == u"quit"_s);
    CHECK(closeChoiceFromName("ask") == CloseMainWindow::Ask);
    CHECK(closeChoiceFromName("keepRunning") == CloseMainWindow::KeepRunning);
    CHECK(closeChoiceFromName("quit") == CloseMainWindow::Quit);
    CHECK(closeChoiceFromName("keep") == std::nullopt);
    CHECK(closeChoiceFromName("") == std::nullopt);
}

TEST_CASE("R10: the old close-to-tray switch becomes keeping GameScrcpy in the tray once, and a choice made later wins")
{
    const Loaded<Settings> kept = load<Settings>(R"({"format": "gamescrcpy.settings", "version": 1,
        "tray": {"closeToTray": true}})");
    CHECK(kept.usable);
    CHECK(kept.diagnostics.empty());
    CHECK(kept.document.tray.closeMainWindow == CloseMainWindow::KeepRunning);

    const Loaded<Settings> off = load<Settings>(R"({"format": "gamescrcpy.settings", "version": 1,
        "tray": {"closeToTray": false}})");
    CHECK(off.usable);
    CHECK(off.diagnostics.empty());
    CHECK(off.document.tray.closeMainWindow == CloseMainWindow::Ask);

    const Loaded<Settings> chosen = load<Settings>(R"({"format": "gamescrcpy.settings", "version": 1,
        "tray": {"closeToTray": true, "closeMainWindow": "quit"}})");
    CHECK(chosen.usable);
    CHECK(chosen.document.tray.closeMainWindow == CloseMainWindow::Quit);

    const Loaded<Settings> fresh = load<Settings>(R"({"format": "gamescrcpy.settings", "version": 1})");
    CHECK(fresh.usable);
    CHECK(fresh.document.tray.closeMainWindow == CloseMainWindow::Ask);

    const std::string written = save(kept.document);
    CHECK(written.find("closeToTray") == std::string::npos);
    CHECK(written.find("closeMainWindow") != std::string::npos);
}

TEST_CASE("R10: an old settings file is read by the program itself, so closing the main window keeps GameScrcpy in the tray")
{
    const TemporaryDirectory directory;
    writeSettings(directory, R"({"format": "gamescrcpy.settings", "version": 1,
        "tray": {"closeToTray": true}, "appearance": {"theme": "light"}})");
    {
        AppSettings settings(directory.path());
        CHECK(settings.values().value(QStringLiteral("tray.closeMainWindow")).toString() == u"keepRunning"_s);
        CHECK(settings.effective({}).tray.closeMainWindow == CloseMainWindow::KeepRunning);
        CHECK(settings.values().value(QStringLiteral("appearance.theme")).toString() == u"light"_s);
        CHECK(settings.setValue(QStringLiteral("appearance.theme"), QStringLiteral("dark")));
    }
    const std::string saved = readSettings(directory);
    CHECK(saved.find("closeMainWindow") != std::string::npos);
    CHECK(saved.find("closeToTray") == std::string::npos);
    AppSettings reopened(directory.path());
    CHECK(reopened.effective({}).tray.closeMainWindow == CloseMainWindow::KeepRunning);
}

TEST_CASE("R10: remembering the close choice writes the setting the next start reads")
{
    const TemporaryDirectory directory;
    {
        AppSettings settings(directory.path());
        CHECK(settings.setValue(QStringLiteral("tray.closeMainWindow"), QStringLiteral("keepRunning")));
        CHECK_FALSE(settings.setValue(QStringLiteral("tray.closeMainWindow"), QStringLiteral("hide")));
    }
    AppSettings reopened(directory.path());
    CHECK(reopened.effective({}).tray.closeMainWindow == CloseMainWindow::KeepRunning);
}
