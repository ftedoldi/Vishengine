#include "LightFactory.h"

#include "Components/BoundingBox.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/Projections.h"
#include "Components/Relationship.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/ViewTransform.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/CoordinateUtils.h"

namespace LightFactory {

void AddPointLight(entt::registry& registry, const entt::entity entity) {
    auto& light{registry.emplace_or_replace<PointLight>(entity)};
    light.Diffuse = glm::vec3{1.f};
    light.Specular = glm::vec3{1.f};
    light.Ambient = glm::vec3{0.05f};

    static_cast<void>(registry.get_or_emplace<BoundingBox>(entity, Box{glm::vec3{-0.15f}, glm::vec3{0.15f}}));
    static_cast<void>(registry.get_or_emplace<RelativeTransform>(entity));
    static_cast<void>(registry.get_or_emplace<WorldTransform>(entity));
    static_cast<void>(registry.get_or_emplace<Relationship>(entity));
    registry.emplace_or_replace<TransformDirtyFlag>(entity);
}

void AddDirectionalLight(entt::registry& registry, const entt::entity entity) {
    registry.emplace_or_replace<DirectionalLight>(entity);

    if (!registry.all_of<RelativeTransform>(entity)) {
        // Tilted mostly downwards, so shadows have a visible length.
        registry.emplace<RelativeTransform>(entity).Value.Rotation = CoordUtils::MakeRotation({.Pitch = -60.f});
    }
    static_cast<void>(registry.get_or_emplace<WorldTransform>(entity));
    static_cast<void>(registry.get_or_emplace<Relationship>(entity));
    registry.emplace_or_replace<TransformDirtyFlag>(entity);

    // Both are recomputed every frame by DirectionalLightSystem from the light's direction and shadow settings.
    static_cast<void>(registry.get_or_emplace<ViewTransform>(entity));
    static_cast<void>(registry.get_or_emplace<Projection>(entity));
}

}
