#pragma once

#include <cstdint>

namespace gs::platform {

bool placeWindowFrame(std::uintptr_t window, int x, int y, int width, int height) noexcept;

}