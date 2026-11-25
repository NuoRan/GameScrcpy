#pragma once

#include "AiService.h"

#include <QString>
#include <QVariantMap>

namespace gs::app {

[[nodiscard]] QString aiContextName(bool longContext);

[[nodiscard]] QVariantMap aiModelOptions(const AiModelTraits& traits, const QString& model);

}