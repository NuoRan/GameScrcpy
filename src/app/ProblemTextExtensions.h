#pragma once

#include "ProblemText.h"

#include <span>

namespace gs::app {

[[nodiscard]] std::span<const ProblemText::Template> extensionProblemTemplates() noexcept;

}
