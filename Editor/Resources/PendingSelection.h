#pragma once

#include "Core/Raycaster.h"

#include <optional>

// What is known about the last click in the viewport, until the mesh under the cursor is known too (see MeshPicking).
struct PendingSelection {
    // The entity without meshes under the cursor at the time of the click.
    std::optional<RaycastHit> BoxHit{};
};
