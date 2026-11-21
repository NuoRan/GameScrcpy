#pragma once

#include <QtCore/qlogging.h>

#include <string_view>

namespace gs::app {

struct SmokeMessage {
    QtMsgType type = QtWarningMsg;
    std::string_view category;
    std::string_view file;
    std::string_view text;
};

[[nodiscard]] bool smokeFromQml(std::string_view category, std::string_view file) noexcept;
[[nodiscard]] bool smokeKnownHarmless(std::string_view text) noexcept;
[[nodiscard]] bool smokeReportsProblem(const SmokeMessage& message) noexcept;

}
