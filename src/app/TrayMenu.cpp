#include "TrayMenu.h"

#include <QtMath>

#include <algorithm>

namespace gs::app {

std::vector<TrayCommand> trayCommands(const std::vector<TrayPhone>& phones)
{
    std::vector<TrayCommand> commands{{TrayCommandKind::Open}};
    const std::size_t shown = std::min(phones.size(), kMaxTrayPhones);
    for (std::size_t index = 0; index < shown; ++index) {
        const TrayPhone& phone = phones[index];
        commands.push_back({.kind = TrayCommandKind::Phone,
                            .serial = phone.serial,
                            .name = phone.name,
                            .mirrored = phone.mirrored});
    }
    if (phones.size() > shown) {
        commands.push_back({TrayCommandKind::MorePhones});
    }
    if (std::any_of(phones.begin(), phones.end(), [](const TrayPhone& phone) { return phone.mirrored; })) {
        commands.push_back({TrayCommandKind::MuteAll});
    }
    commands.push_back({TrayCommandKind::Tasks});
    commands.push_back({TrayCommandKind::Sponsor});
    commands.push_back({TrayCommandKind::Help});
    commands.push_back({TrayCommandKind::Quit});
    return commands;
}

TaskbarEdge taskbarEdge(const QRect& screen, const QRect& work) noexcept
{
    const int bottom = (screen.y() + screen.height()) - (work.y() + work.height());
    const int top = work.y() - screen.y();
    const int left = work.x() - screen.x();
    const int right = (screen.x() + screen.width()) - (work.x() + work.width());
    const int widest = std::max({bottom, top, left, right});
    if (widest <= 0 || widest == bottom) {
        return TaskbarEdge::Bottom;
    }
    if (widest == top) {
        return TaskbarEdge::Top;
    }
    return widest == left ? TaskbarEdge::Left : TaskbarEdge::Right;
}

namespace {

int fitted(int wanted, int start, int length, int size) noexcept
{
    if (size >= length) {
        return start;
    }
    return std::clamp(wanted, start, start + length - size);
}

}

QPoint trayAnchorPoint(const QPoint& native, const std::vector<TrayScreen>& screens) noexcept
{
    for (const TrayScreen& each : screens) {
        const qreal ratio = each.ratio > 0 ? each.ratio : 1;
        const QSize nativeSize(qRound(each.geometry.width() * ratio), qRound(each.geometry.height() * ratio));
        const QPoint origin = each.geometry.topLeft();
        if (!QRect(origin, nativeSize).contains(native)) {
            continue;
        }
        const QPoint local = native - origin;
        return origin + QPoint(qRound(local.x() / ratio), qRound(local.y() / ratio));
    }
    return native;
}

QPoint trayMenuSpot(const QPoint& cursor, const QRect& screen, const QRect& work, const QSize& size) noexcept
{
    const TaskbarEdge edge = taskbarEdge(screen, work);
    int x = edge == TaskbarEdge::Right ? cursor.x() - size.width() : cursor.x();
    int y = edge == TaskbarEdge::Top ? cursor.y() : cursor.y() - size.height();
    if (x + size.width() > work.x() + work.width()) {
        x = cursor.x() - size.width();
    }
    if (x < work.x()) {
        x = cursor.x();
    }
    if (y < work.y()) {
        y = cursor.y();
    }
    if (y + size.height() > work.y() + work.height()) {
        y = cursor.y() - size.height();
    }
    return {fitted(x, work.x(), work.width(), size.width()), fitted(y, work.y(), work.height(), size.height())};
}

TrayMenuPlace trayMenuPlace(const QPoint& cursor, const QRect& screen, const QRect& work, const QSize& card,
                            int lane) noexcept
{
    const QPoint spot = trayMenuSpot(cursor, screen, work, card);
    const int right = (work.x() + work.width()) - (spot.x() + card.width());
    const int left = spot.x() - work.x();
    return {.card = spot, .submenuLeft = right < lane && left > right};
}

settings::CloseMainWindow closeAction(settings::CloseMainWindow preference, bool trayReady) noexcept
{
    if (!trayReady) {
        return settings::CloseMainWindow::Quit;
    }
    return preference;
}

QString closeChoiceName(settings::CloseMainWindow choice)
{
    const std::string_view name = settings::kCloseMainWindowNames[static_cast<std::size_t>(choice)];
    return QString::fromLatin1(name.data(), static_cast<qsizetype>(name.size()));
}

QuitStage quitStageAfter(QuitStage stage, bool windowsLeft) noexcept
{
    if (!windowsLeft) {
        return QuitStage::Running;
    }
    return stage == QuitStage::Closing ? QuitStage::WaitingForWindows : stage;
}

QuitStage quitStageWhenWindowShown(QuitStage stage) noexcept
{
    return stage == QuitStage::WaitingForWindows ? QuitStage::Running : stage;
}

bool quitsWhenLastWindowCloses(QuitStage stage) noexcept
{
    return stage == QuitStage::WaitingForWindows;
}

QuitAnswerOutcome quitAnswerOutcome(QuitStage stage, QuitAnswer answer) noexcept
{
    if (answer == QuitAnswer::KeepEditing) {
        return {.stage = quitStageWhenWindowShown(stage)};
    }
    return {.stage = stage, .closeWindow = stage != QuitStage::Running};
}

std::optional<settings::CloseMainWindow> closeChoiceFromName(std::string_view name) noexcept
{
    for (std::size_t index = 0; index < settings::kCloseMainWindowNames.size(); ++index) {
        if (name == settings::kCloseMainWindowNames[index]) {
            return static_cast<settings::CloseMainWindow>(index);
        }
    }
    return std::nullopt;
}

}
