#pragma once

#include <entt/entt.hpp>

#include <span>

namespace GameEvents {

// The world transform of some entities changed. A single event for all of them: there can be thousands in every frame.
struct TransformsUpdated {
    // Only valid during the event.
    std::span<const entt::entity> Entities{};
};

struct EntityBeginDeletion {
    entt::entity Entity{};
};

}