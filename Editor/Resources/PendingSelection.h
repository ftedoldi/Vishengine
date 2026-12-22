#pragma once

#include "Core/Raycaster.h"

#include <optional>

/**
 * \brief What is known about the last click in the viewport, until the mesh under the cursor is known too: see
 *  MeshPicking.
 */
struct PendingSelection {
    /**
     * \brief The closest entity without meshes that was under the cursor, nothing when there was none.
     */
    std::optional<RaycastHit> BoxHit{};
};
