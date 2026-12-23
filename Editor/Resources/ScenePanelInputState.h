#pragma once

#include <glm/vec2.hpp>

/**
 * \brief What the systems need to know about the scene panel, as the last frame drew it.
 */
struct ScenePanelInputState {
    /**
     * \brief Whether the mouse is over the viewport, and nothing is in front of it.
     */
    bool IsHovered{false};

    /**
     * \brief Whether the keys are for the viewport: the mouse is over it, and no text is being written somewhere else.
     */
    bool HasKeyboard{false};

    /**
     * \brief Whether the gizmo is under the cursor or being dragged: it takes the clicks.
     */
    bool IsGizmoActive{false};

    /**
     * \brief The top left corner of the viewport, in window coordinates.
     */
    glm::vec2 Position{};

    /**
     * \brief The size of the viewport, in window coordinates.
     */
    glm::vec2 Size{};
};
