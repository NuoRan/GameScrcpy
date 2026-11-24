#include "TrayMenu.h"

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
    commands.push_back({TrayCommandKind::Tasks});
    commands.push_back({TrayCommandKind::Quit});
    return commands;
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
