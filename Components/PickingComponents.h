#pragma once

#include "Coordinates/Transform.h"
#include "Core/Raycaster.h"

#include <glm/glm.hpp>

#include <optional>

// Asks which mesh is drawn in a pixel of a view. Whoever needs to know creates an entity with it and destroys it once it has
// been answered: RendererSystem adds a PickResult to it in its next update.
struct PickRequest {
    // The view, as it was drawn: the camera may have moved by the time of the answer.
    Transform ViewTransform{};
    glm::mat4 ProjectionMatrix{1.f};

    // In normalized device coordinates.
    glm::vec2 Position{};

    // In pixels.
    glm::vec2 ViewportSize{1.f};
};

// The answer to a PickRequest: nothing, or the node that owns the mesh.
struct PickResult {
    std::optional<RaycastHit> Hit{};
};

// On the PickRequest of a click that selects an entity.
struct SelectionPick {
    // The entity without meshes under the cursor at the time of the click.
    std::optional<RaycastHit> BoxHit{};
};

// The ray of the last click, on an entity of its own. For debugging, see DebugDrawSettings.
struct PickingRay {
    glm::vec3 Start{};
    glm::vec3 End{};
};
