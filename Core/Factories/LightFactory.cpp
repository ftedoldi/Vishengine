#include "LightFactory.h"

#include "Components/BoundingBox.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/LightCone.h"
#include "Components/Lights/PointLight.h"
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

    static_cast<void>(registry.get_or_emplace<BoundingBox>(entity, Box{glm::vec3{-0.15f}, glm::vec3{0.15f}}));
    TransformUtils::AddTransform(registry, entity);
}

void AddSpotLight(entt::registry& registry, const entt::entity entity) {
    // Before the light, which would give it one that points along -Z.
    TransformUtils::AddTransform(registry, entity, Transform{glm::vec3{0.f}, CoordUtils::MakeRotation({.Pitch = -90.f})});
    AddPointLight(registry, entity);
    registry.emplace_or_replace<LightCone>(entity);
}

void AddDirectionalLight(entt::registry& registry, const entt::entity entity) {
    auto& light{registry.emplace_or_replace<DirectionalLight>(entity)};
    light.Diffuse = glm::vec3{1.f};
    light.Specular = glm::vec3{1.f};

    // Tilted mostly downwards, so shadows have a visible length.
    TransformUtils::AddTransform(registry, entity, Transform{glm::vec3{0.f}, CoordUtils::MakeRotation({.Pitch = -60.f})});
}

#pragma endregion

}
