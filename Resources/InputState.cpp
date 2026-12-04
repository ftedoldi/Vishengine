#include "InputState.h"

#include <cstddef>

#pragma region Queries

bool InputState::IsKeyPressed(const int key) const {
    return Keys[static_cast<std::size_t>(key)];
}

bool InputState::IsMouseButtonPressed(const int button) const {
    return MouseButtons[static_cast<std::size_t>(button)];
}

#pragma endregion
