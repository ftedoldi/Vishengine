#pragma once

#include "Editor/EditorState.h"

#include <entt/entt.hpp>

/**
 * \brief The strip at the top of the editor: the tools of the gizmo, and the controls that run, pause, step and stop the
 *  simulation. It always has the same height.
 */
class ToolbarPanel {
public:
    /**
     * \brief Makes the toolbar.
     * \param editorState The settings of the gizmo, which the toolbar shows and changes. They outlive the toolbar.
     */
    explicit ToolbarPanel(EditorState& editorState);

    /**
     * \brief Tells how high the toolbar is, with the current style of ImGui.
     * \return The height, in pixels.
     */
    [[nodiscard]] static float GetHeight();

    /**
     * \brief Lays out the toolbar, in the current window of ImGui.
     * \param dispatcher Gets the events of what the user asks.
     * \param registry The registry of the scene.
     */
    void Draw(entt::dispatcher& dispatcher, entt::registry& registry);

private:
    EditorState& _editorState;
};
