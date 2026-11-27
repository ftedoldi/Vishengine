#include "LightFactory.h"

#include "Components/Lights/DirectionalLight.h"
#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "Components/Transforms/WorldTransform.h"

#include <glm/gtc/quaternion.hpp>

namespace LightFactory {

void AddDirectionalLight(entt::registry& registry, const entt::entity entity) {
    registry.emplace_or_replace<DirectionalLight>(entity);

    // The light's local forward is -Z; rotating -60° around X tilts it mostly downwards, so shadows have a visible length.
    // Its position is driven by TransformSystem, which keeps it ShadowDistance behind the active camera.
    auto& worldTransform{registry.get_or_emplace<WorldTransform>(entity)};
    worldTransform.Value.Rotation = glm::angleAxis(glm::radians(-60.f), glm::vec3{1.f, 0.f, 0.f});

    // Both are recomputed every frame by TransformSystem from the light's transform and shadow settings.
    static_cast<void>(registry.get_or_emplace<ViewTransform>(entity));
    static_cast<void>(registry.get_or_emplace<Projection>(entity));
}

}
