#pragma once

#include "Editor/EditorState.h"

#include <entt/entt.hpp>

// The strip at the top of the editor: gizmo tools on the left, play controls in the middle.
//
// The play controls run, pause and step the simulation, through SimulationSettings.
//
// It is drawn inside the main editor window, above the dock space, so it always keeps the same height.
class ToolbarPanel {
public:
    explicit ToolbarPanel(EditorState& editorState);

    // Height of the toolbar for the current style.
    [[nodiscard]] static float GetHeight();

    void Draw(entt::registry& registry);

private:
    EditorState& _editorState;
};
