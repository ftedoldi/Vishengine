#pragma once

#include "Core/Raycaster.h"

#include <glm/vec3.hpp>

#include <optional>

// On the PickRequest of a click that selects an entity.
struct SelectionPick {
    // The entity without meshes under the cursor at the time of the click.
    std::optional<RaycastHit> BoxHit{};
};

// The ray of the last click, on an entity of its own. See PickingRaySystem.
struct PickingRay {
    glm::vec3 Start{};
    glm::vec3 End{};
};
