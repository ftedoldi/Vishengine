#pragma once

#include <entt/entt.hpp>

#include <vector>

// The entities whose world transform changed in the last update of TransformSystem, which writes it from scratch every time: whoever
// is interested only reads it. A single list, because there can be thousands. The entities may have been destroyed in the meantime.
struct TransformChanges {
    std::vector<entt::entity> Entities{};
};
