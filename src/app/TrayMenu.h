#pragma once

#include "Settings.h"

#include <QPoint>
#include <QRect>
#include <QSize>
#include <QString>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace gs::app {

struct TrayPhone {
    QString serial;
    QString name;
    bool mirrored = false;

    friend bool operator==(const TrayPhone&, const TrayPhone&) = default;
};

enum class TrayCommandKind : std::uint8_t { Open, Phone, MorePhones, MuteAll, Tasks, Sponsor, Help, Quit };

struct TrayCommand {
    TrayCommandKind kind = TrayCommandKind::Open;
    QString serial;
    QString name;
    bool mirrored = false;

    friend bool operator==(const TrayCommand&, const TrayCommand&) = default;
};

inline constexpr std::size_t kMaxTrayPhones = 8;

[[nodiscard]] std::vector<TrayCommand> trayCommands(const std::vector<TrayPhone>& phones);

enum class TaskbarEdge : std::uint8_t { Bottom, Top, Left, Right };

[[nodiscard]] TaskbarEdge taskbarEdge(const QRect& screen, const QRect& work) noexcept;

struct TrayScreen {
    QRect geometry;
    qreal ratio = 1;

    friend bool operator==(const TrayScreen&, const TrayScreen&) = default;
};

[[nodiscard]] QPoint trayAnchorPoint(const QPoint& native, const std::vector<TrayScreen>& screens) noexcept;

[[nodiscard]] QPoint trayMenuSpot(const QPoint& cursor, const QRect& screen, const QRect& work, const QSize& size) noexcept;

struct TrayMenuPlace {
    QPoint card;
    bool submenuLeft = false;

    friend bool operator==(const TrayMenuPlace&, const TrayMenuPlace&) = default;
};

[[nodiscard]] TrayMenuPlace trayMenuPlace(const QPoint& cursor, const QRect& screen, const QRect& work,
                                          const QSize& card, int lane) noexcept;

[[nodiscard]] settings::CloseMainWindow closeAction(settings::CloseMainWindow preference, bool trayReady) noexcept;

enum class QuitStage : std::uint8_t { Running, Closing, WaitingForWindows };

[[nodiscard]] QuitStage quitStageAfter(QuitStage stage, bool windowsLeft) noexcept;

[[nodiscard]] QuitStage quitStageWhenWindowShown(QuitStage stage) noexcept;

[[nodiscard]] bool quitsWhenLastWindowCloses(QuitStage stage) noexcept;

enum class QuitAnswer : std::uint8_t { LeaveEditing, KeepEditing };

struct QuitAnswerOutcome {
    QuitStage stage = QuitStage::Running;
    bool closeWindow = false;

    friend bool operator==(const QuitAnswerOutcome&, const QuitAnswerOutcome&) = default;
};

[[nodiscard]] QuitAnswerOutcome quitAnswerOutcome(QuitStage stage, QuitAnswer answer) noexcept;

[[nodiscard]] QString closeChoiceName(settings::CloseMainWindow choice);

[[nodiscard]] std::optional<settings::CloseMainWindow> closeChoiceFromName(std::string_view name) noexcept;

}
