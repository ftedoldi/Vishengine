#include "PhysicsFactory.h"

#include "Components/BoundingBox.h"
#include "Components/MeshNode.h"
#include "Components/Physics/PlaneCollider.h"
#include "Core/TransformUtils.h"

namespace {

// Something to click on, around the entity of an object whose particles go elsewhere.
const Box PickingBox{glm::vec3{-0.1f}, glm::vec3{0.1f}};

}

namespace PhysicsFactory {

#pragma region Particle objects

bool CanAddParticleObject(const entt::registry& registry, const entt::entity entity) {
    // One for each entity: its ParticleBody says where the particles are.
    return !registry.any_of<Rope, Cloth, LooseParticles>(entity);
}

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

#pragma endregion

#pragma region Colliders

void AddPlaneCollider(entt::registry& registry, const entt::entity entity) {
    static_cast<void>(registry.get_or_emplace<PlaneCollider>(entity));
    TransformUtils::AddTransform(registry, entity);
}

void AddSphereCollider(entt::registry& registry, const entt::entity entity, const SphereCollider& sphere) {
    registry.emplace_or_replace<SphereCollider>(entity, sphere);
    static_cast<void>(registry.get_or_emplace<BoundingBox>(entity, Box{glm::vec3{-sphere.Radius}, glm::vec3{sphere.Radius}}));
    TransformUtils::AddTransform(registry, entity);
}

void AddBoxCollider(entt::registry& registry, const entt::entity entity, const BoxCollider& box) {
    registry.emplace_or_replace<BoxCollider>(entity, box);
    static_cast<void>(registry.get_or_emplace<BoundingBox>(entity, Box{-box.HalfSize, box.HalfSize}));
    TransformUtils::AddTransform(registry, entity);
}

void AddCapsuleCollider(entt::registry& registry, const entt::entity entity, const CapsuleCollider& capsule) {
    registry.emplace_or_replace<CapsuleCollider>(entity, capsule);
    const glm::vec3 halfSize{capsule.Radius, capsule.HalfHeight + capsule.Radius, capsule.Radius};
    static_cast<void>(registry.get_or_emplace<BoundingBox>(entity, Box{-halfSize, halfSize}));
    TransformUtils::AddTransform(registry, entity);
}

void AddMeshCollider(entt::registry& registry, const entt::entity entity) {
    static_cast<void>(registry.get_or_emplace<MeshCollider>(entity));
    TransformUtils::AddTransform(registry, entity);
}

bool CanAddMeshCollider(const entt::registry& registry, const entt::entity entity) {
    return registry.all_of<MeshNode>(entity) && !registry.all_of<MeshCollider>(entity);
}

#pragma endregion

}
