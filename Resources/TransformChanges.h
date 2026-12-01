#pragma once

#include <entt/entt.hpp>

#include <vector>

// The entities whose world transform changed in this frame: a single list, because there can be thousands.
// Written by TransformSystem, emptied by DestroyEventsSystem at the end of the frame. The entities may have been destroyed in
// the meantime.
struct TransformChanges {
    std::vector<entt::entity> Entities{};
};
