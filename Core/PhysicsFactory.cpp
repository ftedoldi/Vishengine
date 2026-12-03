#include "PhysicsFactory.h"

#include "Components/BoundingBox.h"
#include "Components/Physics/PlaneCollider.h"
#include "TransformUtils.h"

namespace {

// Something to click on, around the entity of an object whose particles go elsewhere.
const Box PickingBox{glm::vec3{-0.1f}, glm::vec3{0.1f}};

}

namespace PhysicsFactory {

void AddRope(entt::registry& registry, const entt::entity entity, const Rope& rope) {
    registry.emplace_or_replace<Rope>(entity, rope);
    static_cast<void>(registry.get_or_emplace<BoundingBox>(entity, PickingBox));
    TransformUtils::AddTransform(registry, entity);
}

void AddCloth(entt::registry& registry, const entt::entity entity, const Cloth& cloth) {
    registry.emplace_or_replace<Cloth>(entity, cloth);
    static_cast<void>(registry.get_or_emplace<BoundingBox>(entity, PickingBox));
    TransformUtils::AddTransform(registry, entity);
}

void AddLooseParticles(entt::registry& registry, const entt::entity entity, const LooseParticles& particles) {
    registry.emplace_or_replace<LooseParticles>(entity, particles);
    static_cast<void>(registry.get_or_emplace<BoundingBox>(entity, PickingBox));
    TransformUtils::AddTransform(registry, entity);
}

void AddPlaneCollider(entt::registry& registry, const entt::entity entity) {
    static_cast<void>(registry.get_or_emplace<PlaneCollider>(entity));
    TransformUtils::AddTransform(registry, entity);
}

}
