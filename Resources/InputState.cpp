#include "InputState.h"

#include <cstddef>

#pragma region Queries

bool InputState::IsKeyDown(const int key) const {
    return Keys[static_cast<std::size_t>(key)];
}

bool InputState::IsMouseButtonDown(const int button) const {
    return MouseButtons[static_cast<std::size_t>(button)];
}

#pragma endregion
