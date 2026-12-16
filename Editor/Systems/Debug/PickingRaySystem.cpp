#include "PickingRaySystem.h"

#include "Debug/Draw/DebugLines.h"
#include "Debug/Draw/DebugShowFlags.h"
#include "Editor/Resources/ViewportClick.h"

#include <glm/vec3.hpp>

namespace {

constexpr glm::vec3 PickingRayColor{0.f, 1.f, 0.f};

constexpr float PickingRaySeconds{5.f};

}

void PickingRaySystem::Update(entt::registry& registry) {
    const auto* const showFlags{registry.ctx().find<const DebugShowFlags>()};
    const auto* const click{registry.ctx().find<const ViewportClick>()};
    auto* const debugLines{registry.ctx().find<DebugLines>()};
    if (!showFlags || !showFlags->PickingRay || !click || !click->PickingRay || !debugLines) {
        return;
    }
    const auto& ray{*click->PickingRay};
    debugLines->Add(ray.Origin, ray.Origin + ray.MaxDistance * ray.Direction, PickingRayColor, PickingRaySeconds);
}
