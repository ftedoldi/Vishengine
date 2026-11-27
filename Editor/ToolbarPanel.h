#pragma once

#include "EditorState.h"

/**
 * @brief The strip at the top of the editor: gizmo tools on the left, play controls in the middle.
 *
 * It is drawn inside the main editor window, above the dock space, so it always keeps the same height.
 */
class ToolbarPanel {
public:
    explicit ToolbarPanel(EditorState& editorState);

    // Height of the toolbar for the current style.
    [[nodiscard]] static float GetHeight();

    void Draw();

private:
    EditorState& _editorState;
};
