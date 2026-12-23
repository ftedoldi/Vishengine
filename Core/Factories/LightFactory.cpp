#include "LightFactory.h"

#include "Components/BoundingBox.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "Coordinates/CoordinateUtils.h"
#include "Coordinates/Transform.h"
#include "DataStructures/Box.h"
#include "Core/TransformUtils.h"

namespace LightFactory {

#pragma region Lights

bool CanAddLight(const entt::registry& registry, const entt::entity entity) {
    // One for each entity: the light shines from its transform.
    return !registry.any_of<PointLight, DirectionalLight>(entity);
}

void AddPointLight(entt::registry& registry, const entt::entity entity) {
    auto& light{registry.emplace_or_replace<PointLight>(entity)};
    light.Diffuse = glm::vec3{1.f};
    light.Specular = glm::vec3{1.f};
    light.Ambient = glm::vec3{0.05f};

    static_cast<void>(registry.get_or_emplace<BoundingBox>(entity, Box{glm::vec3{-0.15f}, glm::vec3{0.15f}}));
    TransformUtils::AddTransform(registry, entity);
}

void AddDirectionalLight(entt::registry& registry, const entt::entity entity) {
    registry.emplace_or_replace<DirectionalLight>(entity);

    // Tilted mostly downwards, so shadows have a visible length.
    TransformUtils::AddTransform(registry, entity, Transform{glm::vec3{0.f}, CoordUtils::MakeRotation({.Pitch = -60.f})});

    // Both are recomputed every frame by DirectionalLightSystem from the light's direction and shadow settings.
    static_cast<void>(registry.get_or_emplace<ViewTransform>(entity));
    static_cast<void>(registry.get_or_emplace<Projection>(entity));
}

#pragma endregion

}
