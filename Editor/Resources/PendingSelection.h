#pragma once

#include "Core/Raycaster.h"

#include <entt/entt.hpp>

#include <optional>

// The last click in the viewport, until it is known what is under the cursor.
struct PendingSelection {
    // The PickRequest of the click. Null when there is nothing to wait for.
    entt::entity Request{entt::null};

    // The entity without meshes under the cursor at the time of the click.
    std::optional<RaycastHit> BoxHit{};
};
