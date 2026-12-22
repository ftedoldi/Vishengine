#pragma once

#include "imgui.h"
#include "ImGuizmo.h"

/**
 * \brief The settings of the editor that several panels share: the toolbar shows and changes them, the scene panel
 *  uses them.
 */
struct EditorState {
    /**
     * \brief What the gizmo does to the selected entity: it moves it, turns it or scales it.
     */
    ImGuizmo::OPERATION GizmoOperation{ImGuizmo::TRANSLATE};

    /**
     * \brief Whether the gizmo follows the axes of the world or the ones of the entity. To scale, it always follows
     *  the ones of the entity.
     */
    ImGuizmo::MODE GizmoMode{ImGuizmo::WORLD};

    /**
     * \brief The step that the gizmo moves an entity by while Ctrl is held, in world units.
     */
    float TranslationSnap{0.5f};

    /**
     * \brief The step that the gizmo turns an entity by while Ctrl is held, in degrees.
     */
    float RotationSnapDegrees{15.f};

    /**
     * \brief The step that the gizmo scales an entity by while Ctrl is held.
     */
    float ScaleSnap{0.1f};

    /**
     * \brief Asks to put the panels back where they are at the first start. It is false again when it is done.
     */
    bool ResetLayoutRequested{false};
};
