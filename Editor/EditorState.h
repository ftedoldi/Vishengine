#pragma once

// ImGuizmo.h expects imgui.h to be included first.
#include "imgui.h"
#include "ImGuizmo.h"

// Editor-wide settings shared by several panels (e.g. the toolbar edits them, the scene panel uses them).
struct EditorState {
    ImGuizmo::OPERATION GizmoOperation{ImGuizmo::TRANSLATE};

    ImGuizmo::MODE GizmoMode{ImGuizmo::WORLD};

    // Snap increments used while Ctrl is held.
    float TranslationSnap{0.5f};
    float RotationSnapDegrees{15.f};
    float ScaleSnap{0.1f};

    // Set by the View menu: the dock layout is rebuilt on the next frame.
    bool ResetLayoutRequested{false};
};
