#pragma once

#include <glm/vec2.hpp>

// What the systems need to know about the Scene panel, as it was drawn by the last frame. Written by the editor.
struct ScenePanelInputState {
    bool IsHovered{false};

    // The transform gizmo is under the cursor or being dragged: it takes the clicks.
    bool IsGizmoActive{false};

    // Of the viewport, in window coordinates.
    glm::vec2 Position{};
    glm::vec2 Size{};
};
