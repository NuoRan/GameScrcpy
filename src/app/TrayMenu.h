#pragma once

#include "Settings.h"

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

enum class TrayCommandKind : std::uint8_t { Open, Phone, MorePhones, Tasks, Quit };

struct TrayCommand {
    TrayCommandKind kind = TrayCommandKind::Open;
    QString serial;
    QString name;
    bool mirrored = false;

    friend bool operator==(const TrayCommand&, const TrayCommand&) = default;
};

inline constexpr std::size_t kMaxTrayPhones = 8;

[[nodiscard]] std::vector<TrayCommand> trayCommands(const std::vector<TrayPhone>& phones);

[[nodiscard]] settings::CloseMainWindow closeAction(settings::CloseMainWindow preference, bool trayReady) noexcept;

enum class QuitStage : std::uint8_t { Running, Closing, WaitingForWindows };

[[nodiscard]] QuitStage quitStageAfter(QuitStage stage, bool windowsLeft) noexcept;

[[nodiscard]] QuitStage quitStageWhenWindowShown(QuitStage stage) noexcept;

[[nodiscard]] bool quitsWhenLastWindowCloses(QuitStage stage) noexcept;

[[nodiscard]] QString closeChoiceName(settings::CloseMainWindow choice);

[[nodiscard]] std::optional<settings::CloseMainWindow> closeChoiceFromName(std::string_view name) noexcept;

}
