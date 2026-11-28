#pragma once

#include <nlohmann/json.hpp>

#include <QVariant>

namespace gs::app {

[[nodiscard]] nlohmann::json jsonOf(const QVariant& value);

}
