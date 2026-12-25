#include "PhysicsFactory.h"

#include "Components/BoundingBox.h"
#include "Components/MeshNode.h"
#include "Components/ModelNode.h"
#include "Components/Physics/PhysicsEffectTag.h"
#include "Components/Physics/PlaneCollider.h"
#include "DataStructures/Box.h"
#include "Core/TransformUtils.h"

namespace {

// Something to click on, around the entity of an object whose particles go elsewhere.
const Box PickingBox{glm::vec3{-0.1f}, glm::vec3{0.1f}};

// The box holds the colliders as they are now. The one of a mesh node is the one of its meshes.
void FitBoxToColliders(entt::registry& registry, const entt::entity entity) {
    if (registry.all_of<MeshNode>(entity)) {
        return;
    }
    // Small around the entity of an object, and when its last collider is gone.
    const auto hasShape{registry.any_of<SphereCollider, BoxCollider, CapsuleCollider>(entity)};
    auto bounds{!hasShape || registry.any_of<Rope, Cloth, LooseParticles>(entity) ? PickingBox : Box::Empty()};
    if (const auto* const sphere{registry.try_get<const SphereCollider>(entity)}) {
        bounds.Grow(Box{glm::vec3{-sphere->Radius}, glm::vec3{sphere->Radius}});
    }
    if (const auto* const box{registry.try_get<const BoxCollider>(entity)}) {
        bounds.Grow(Box{-box->HalfExtents, box->HalfExtents});
    }
    if (const auto* const capsule{registry.try_get<const CapsuleCollider>(entity)}) {
        const glm::vec3 halfSize{capsule->Radius, capsule->HalfHeight + capsule->Radius, capsule->Radius};
        bounds.Grow(Box{-halfSize, halfSize});
    }
    registry.emplace_or_replace<BoundingBox>(entity, bounds);
}

}

namespace PhysicsFactory {

#pragma region Particle objects

bool CanAddParticleObject(const entt::registry& registry, const entt::entity entity) {
    // One for each entity: its ParticleBody says where the particles are.
    return !registry.any_of<Rope, Cloth, LooseParticles>(entity);
}

bool CanAddEffect(const entt::registry& registry, const entt::entity entity) {
    return registry.any_of<Rope, Cloth, LooseParticles>(entity) && !registry.all_of<PhysicsEffectTag>(entity);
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
    registry.get_or_emplace<PlaneCollider>(entity);
    TransformUtils::AddTransform(registry, entity);
}

void AddSphereCollider(entt::registry& registry, const entt::entity entity, const SphereCollider& sphere) {
    registry.emplace_or_replace<SphereCollider>(entity, sphere);
    FitBoxToColliders(registry, entity);
    TransformUtils::AddTransform(registry, entity);
}

void AddBoxCollider(entt::registry& registry, const entt::entity entity, const BoxCollider& box) {
    registry.emplace_or_replace<BoxCollider>(entity, box);
    FitBoxToColliders(registry, entity);
    TransformUtils::AddTransform(registry, entity);
}

void AddCapsuleCollider(entt::registry& registry, const entt::entity entity, const CapsuleCollider& capsule) {
    registry.emplace_or_replace<CapsuleCollider>(entity, capsule);
    FitBoxToColliders(registry, entity);
    TransformUtils::AddTransform(registry, entity);
}

bool CanAddMeshCollider(const entt::registry& registry, const entt::entity entity) {
    return registry.any_of<MeshNode, ModelNode>(entity) && !registry.all_of<MeshCollider>(entity);
}

void AddMeshCollider(entt::registry& registry, const entt::entity entity) {
    registry.get_or_emplace<MeshCollider>(entity);
    TransformUtils::AddTransform(registry, entity);
}

void RemoveSphereCollider(entt::registry& registry, const entt::entity entity) {
    registry.remove<SphereCollider>(entity);
    FitBoxToColliders(registry, entity);
    TransformUtils::AddTransform(registry, entity);
}

void RemoveBoxCollider(entt::registry& registry, const entt::entity entity) {
    registry.remove<BoxCollider>(entity);
    FitBoxToColliders(registry, entity);
    TransformUtils::AddTransform(registry, entity);
}

void RemoveCapsuleCollider(entt::registry& registry, const entt::entity entity) {
    registry.remove<CapsuleCollider>(entity);
    FitBoxToColliders(registry, entity);
    TransformUtils::AddTransform(registry, entity);
}

#pragma endregion

}
