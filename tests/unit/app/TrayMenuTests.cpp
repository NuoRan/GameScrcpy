#include "AppSettings.h"
#include "TrayMenu.h"

#include <doctest/doctest.h>

#include <QPoint>
#include <QRect>
#include <QSize>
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
using gs::app::TaskbarEdge;
using gs::app::taskbarEdge;
using gs::app::TrayCommand;
using gs::app::TrayCommandKind;
using gs::app::TrayMenuPlace;
using gs::app::trayAnchorPoint;
using gs::app::trayMenuPlace;
using gs::app::trayMenuSpot;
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

TEST_CASE("R10: the tray menu opens the window, then the phones, muting, the tasks, sponsoring, help and quitting")
{
    CHECK(trayCommands({}) == std::vector<TrayCommand>{
                                  {.kind = TrayCommandKind::Open},
                                  {.kind = TrayCommandKind::Tasks},
                                  {.kind = TrayCommandKind::Sponsor},
                                  {.kind = TrayCommandKind::Help},
                                  {.kind = TrayCommandKind::Quit},
                              });
    CHECK(trayCommands({phone(1, true)}) == std::vector<TrayCommand>{
                                                {.kind = TrayCommandKind::Open},
                                                {.kind = TrayCommandKind::Phone,
                                                 .serial = u"serial-1"_s,
                                                 .name = u"Phone 1"_s,
                                                 .mirrored = true},
                                                {.kind = TrayCommandKind::MuteAll},
                                                {.kind = TrayCommandKind::Tasks},
                                                {.kind = TrayCommandKind::Sponsor},
                                                {.kind = TrayCommandKind::Help},
                                                {.kind = TrayCommandKind::Quit},
                                            });
    CHECK(trayCommands({phone(1, false)}) == std::vector<TrayCommand>{
                                                 {.kind = TrayCommandKind::Open},
                                                 {.kind = TrayCommandKind::Phone,
                                                  .serial = u"serial-1"_s,
                                                  .name = u"Phone 1"_s,
                                                  .mirrored = false},
                                                 {.kind = TrayCommandKind::Tasks},
                                                 {.kind = TrayCommandKind::Sponsor},
                                                 {.kind = TrayCommandKind::Help},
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
    CHECK(listed.size() == 1 + kMaxTrayPhones + 1 + 4);
    CHECK(listed[1].serial == u"serial-1"_s);
    CHECK_FALSE(listed[1].mirrored);
    CHECK(listed[3].mirrored);
    CHECK(listed[kMaxTrayPhones].serial == u"serial-8"_s);
    CHECK(listed[kMaxTrayPhones + 1].kind == TrayCommandKind::MuteAll);
    CHECK(std::none_of(listed.begin(), listed.end(),
                       [](const TrayCommand& command) { return command.kind == TrayCommandKind::MorePhones; }));

    eight.push_back(phone(9, false));
    const std::vector<TrayCommand> more = trayCommands(eight);
    CHECK(more.size() == 1 + kMaxTrayPhones + 1 + 1 + 4);
    CHECK(more[kMaxTrayPhones].serial == u"serial-8"_s);
    CHECK(more[kMaxTrayPhones + 1].kind == TrayCommandKind::MorePhones);
    CHECK(more[kMaxTrayPhones + 2].kind == TrayCommandKind::MuteAll);
    CHECK(more[kMaxTrayPhones + 3].kind == TrayCommandKind::Tasks);
    CHECK(more.back().kind == TrayCommandKind::Quit);
    CHECK(std::none_of(more.begin(), more.end(),
                       [](const TrayCommand& command) { return command.serial == u"serial-9"_s; }));
}

TEST_CASE("the tray menu finds the taskbar on the edge the work area gives up")
{
    const QRect screen(0, 0, 1920, 1080);
    CHECK(taskbarEdge(screen, QRect(0, 0, 1920, 1032)) == TaskbarEdge::Bottom);
    CHECK(taskbarEdge(screen, QRect(0, 48, 1920, 1032)) == TaskbarEdge::Top);
    CHECK(taskbarEdge(screen, QRect(62, 0, 1858, 1080)) == TaskbarEdge::Left);
    CHECK(taskbarEdge(screen, QRect(0, 0, 1858, 1080)) == TaskbarEdge::Right);
    CHECK(taskbarEdge(screen, screen) == TaskbarEdge::Bottom);
    CHECK(taskbarEdge(QRect(1920, -200, 2560, 1440), QRect(1920, -200, 2560, 1392)) == TaskbarEdge::Bottom);
}

TEST_CASE("R12: the tray menu opens at the icon the notification area reported, not at the pointer")
{
    const QRect screen(0, 0, 1920, 1080);
    const QRect work(0, 0, 1920, 1032);
    const QSize card(300, 400);
    const int lane = 206;

    const QPoint anchor = trayAnchorPoint(QPoint(1490, 1060), {{.geometry = screen, .ratio = 1}});
    CHECK(anchor == QPoint(1490, 1060));
    CHECK(trayMenuPlace(anchor, screen, work, card, lane).card == QPoint(1490, 632));

    const QPoint pointer = QPoint(600, 500);
    CHECK(pointer != anchor);
    CHECK(trayMenuPlace(pointer, screen, work, card, lane).card == QPoint(600, 100));
}

TEST_CASE("R12: a notification area anchor reported in physical pixels lands where the icon is drawn")
{
    const QRect screen(0, 0, 1280, 720);
    const std::vector<gs::app::TrayScreen> doubled{{.geometry = screen, .ratio = 2}};

    CHECK(trayAnchorPoint(QPoint(2400, 1300), doubled) == QPoint(1200, 650));
    CHECK(trayAnchorPoint(QPoint(0, 0), doubled) == QPoint(0, 0));
    CHECK(trayAnchorPoint(QPoint(2600, 1300), doubled) == QPoint(2600, 1300));

    const QRect laptop(0, 0, 1536, 864);
    CHECK(trayAnchorPoint(QPoint(1000, 800), {{.geometry = laptop, .ratio = 1.25}}) == QPoint(800, 640));

    const QRect wide(0, 0, 2560, 1440);
    const QPoint onIcon = trayAnchorPoint(QPoint(2400, 1300), {{.geometry = wide, .ratio = 2}});
    CHECK(onIcon == QPoint(1200, 650));
    CHECK(trayMenuPlace(onIcon, wide, QRect(0, 0, 2560, 1392), QSize(300, 400), 206).card == QPoint(1200, 250));
}

TEST_CASE("the tray menu opens next to the pointer, away from the taskbar, and stays inside the work area")
{
    const QRect screen(0, 0, 1920, 1080);
    const QSize card(300, 400);

    const QRect bottom(0, 0, 1920, 1032);
    CHECK(trayMenuSpot(QPoint(1500, 1056), screen, bottom, card) == QPoint(1500, 632));
    CHECK(trayMenuSpot(QPoint(1800, 1056), screen, bottom, card) == QPoint(1500, 632));
    CHECK(trayMenuSpot(QPoint(1919, 1079), screen, bottom, card) == QPoint(1619, 632));

    const QRect top(0, 48, 1920, 1032);
    CHECK(trayMenuSpot(QPoint(1500, 24), screen, top, card) == QPoint(1500, 48));
    CHECK(trayMenuSpot(QPoint(1800, 24), screen, top, card) == QPoint(1500, 48));

    const QRect left(62, 0, 1858, 1080);
    CHECK(trayMenuSpot(QPoint(31, 1000), screen, left, card) == QPoint(62, 600));
    CHECK(trayMenuSpot(QPoint(31, 100), screen, left, card) == QPoint(62, 100));

    const QRect right(0, 0, 1858, 1080);
    CHECK(trayMenuSpot(QPoint(1889, 1000), screen, right, card) == QPoint(1558, 600));
    CHECK(trayMenuSpot(QPoint(1889, 100), screen, right, card) == QPoint(1558, 100));

    const QRect second(1920, -200, 2560, 1392);
    CHECK(trayMenuSpot(QPoint(4400, 1216), QRect(1920, -200, 2560, 1440), second, card) == QPoint(4100, 792));

    const QRect tiny(0, 0, 200, 300);
    CHECK(trayMenuSpot(QPoint(150, 290), QRect(0, 0, 200, 340), tiny, card) == QPoint(0, 0));
}

TEST_CASE("the tray menu leaves room for a phone's submenu on the side the screen has space for")
{
    const QRect screen(0, 0, 1920, 1080);
    const QRect work(0, 0, 1920, 1032);
    const QSize card(300, 400);
    const int lane = 206;

    const TrayMenuPlace nearRight = trayMenuPlace(QPoint(1800, 1056), screen, work, card, lane);
    CHECK(nearRight.card == QPoint(1500, 632));
    CHECK(nearRight.submenuLeft);

    const TrayMenuPlace roomy = trayMenuPlace(QPoint(1200, 1056), screen, work, card, lane);
    CHECK(roomy.card == QPoint(1200, 632));
    CHECK_FALSE(roomy.submenuLeft);

    const TrayMenuPlace leftTaskbar = trayMenuPlace(QPoint(31, 1000), screen, QRect(62, 0, 1858, 1080), card, lane);
    CHECK(leftTaskbar.card == QPoint(62, 600));
    CHECK_FALSE(leftTaskbar.submenuLeft);

    const TrayMenuPlace narrow =
        trayMenuPlace(QPoint(100, 1056), QRect(0, 0, 500, 1080), QRect(0, 0, 500, 1032), card, lane);
    CHECK(narrow.card == QPoint(100, 632));
    CHECK_FALSE(narrow.submenuLeft);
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

TEST_CASE("R12: answering the window that asks about its changes settles the quit that waits for it")
{
    using gs::app::QuitAnswer;
    using gs::app::QuitAnswerOutcome;
    using gs::app::QuitStage;
    using gs::app::quitAnswerOutcome;
    using gs::app::quitStageAfter;
    using gs::app::quitsWhenLastWindowCloses;

    CHECK(quitAnswerOutcome(QuitStage::WaitingForWindows, QuitAnswer::LeaveEditing) ==
          QuitAnswerOutcome{.stage = QuitStage::WaitingForWindows, .closeWindow = true});
    CHECK(quitAnswerOutcome(QuitStage::WaitingForWindows, QuitAnswer::KeepEditing) ==
          QuitAnswerOutcome{.stage = QuitStage::Running, .closeWindow = false});
    CHECK(quitAnswerOutcome(QuitStage::Closing, QuitAnswer::LeaveEditing) ==
          QuitAnswerOutcome{.stage = QuitStage::Closing, .closeWindow = true});
    CHECK(quitAnswerOutcome(QuitStage::Running, QuitAnswer::LeaveEditing) ==
          QuitAnswerOutcome{.stage = QuitStage::Running, .closeWindow = false});
    CHECK(quitAnswerOutcome(QuitStage::Running, QuitAnswer::KeepEditing) ==
          QuitAnswerOutcome{.stage = QuitStage::Running, .closeWindow = false});

    const QuitStage waiting = quitStageAfter(QuitStage::Closing, true);
    CHECK(waiting == QuitStage::WaitingForWindows);

    const QuitAnswerOutcome leave = quitAnswerOutcome(waiting, QuitAnswer::LeaveEditing);
    CHECK(leave.closeWindow);
    CHECK(quitsWhenLastWindowCloses(leave.stage));
    CHECK(quitStageAfter(leave.stage, false) == QuitStage::Running);

    const QuitAnswerOutcome keep = quitAnswerOutcome(waiting, QuitAnswer::KeepEditing);
    CHECK_FALSE(keep.closeWindow);
    CHECK_FALSE(quitsWhenLastWindowCloses(keep.stage));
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
