#include "PickingRaySystem.h"

#include "Components/DebugLine.h"
#include "Editor/Components/SelectionPicking.h"
#include "Editor/Resources/DebugDrawSettings.h"

void PickingRaySystem::Update(entt::registry& registry) {
    const auto* const settings{registry.ctx().find<const DebugDrawSettings>()};
    const bool isShown{settings && settings->ShowPickingRay};
    registry.view<const PickingRay>().each([&registry, isShown](const entt::entity entity, const PickingRay& ray) {
        if (isShown) {
            registry.emplace_or_replace<DebugLine>(entity, ray.Start, ray.End);
        } else {
            registry.remove<DebugLine>(entity);
        }
    });
}
