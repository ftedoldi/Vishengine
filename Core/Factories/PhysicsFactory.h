#pragma once

#include "Components/Physics/BoxCollider.h"
#include "Components/Physics/CapsuleCollider.h"
#include "Components/Physics/Cloth.h"
#include "Components/Physics/LooseParticles.h"
#include "Components/Physics/MeshCollider.h"
#include "Components/Physics/Rope.h"
#include "Components/Physics/SphereCollider.h"

#include <entt/entt.hpp>

// The only place that knows which components a simulated object is made of. PhysicsSystem makes the particles of an object in its next
// update. Called for an entity that already is that object, it gives it another description: PhysicsSystem then makes it again.
namespace PhysicsFactory {

#pragma region Particle objects

/**
 * @brief Tells whether an entity can become an object made of particles.
 * @param registry Registry of the entity.
 * @param entity Entity to check.
 * @return False if the entity already is a rope, a cloth or a block of loose particles.
 */
[[nodiscard]] bool CanAddParticleObject(const entt::registry& registry, entt::entity entity);

// Makes entity a rope that hangs from it (see Rope), with its transform and a small box to pick it with.
void AddRope(entt::registry& registry, entt::entity entity, const Rope& rope = {});

// Makes entity a cloth held by it (see Cloth), with its transform and a small box to pick it with.
void AddCloth(entt::registry& registry, entt::entity entity, const Cloth& cloth = {});

// Makes entity a block of loose particles around it (see LooseParticles), with its transform and a small box to pick it with.
void AddLooseParticles(entt::registry& registry, entt::entity entity, const LooseParticles& particles = {});

#pragma endregion

#pragma region Colliders

// Makes entity a plane that the particles do not go through (see PlaneCollider), with its transform.
void AddPlaneCollider(entt::registry& registry, entt::entity entity);

// Makes entity a sphere that the particles do not go into (see SphereCollider), with its transform and a box as large as it to pick
// it with.
void AddSphereCollider(entt::registry& registry, entt::entity entity, const SphereCollider& sphere = {});

// Makes entity a box that the particles do not go into (see BoxCollider), with its transform and itself to pick it with.
void AddBoxCollider(entt::registry& registry, entt::entity entity, const BoxCollider& box = {});

// Makes entity a capsule that the particles do not go into (see CapsuleCollider), with its transform and a box as large as it to
// pick it with.
void AddCapsuleCollider(entt::registry& registry, entt::entity entity, const CapsuleCollider& capsule = {});

// Makes the meshes of entity, a mesh node, surfaces that the particles do not go through (see MeshCollider).
void AddMeshCollider(entt::registry& registry, entt::entity entity);

/**
 * @brief Tells whether the meshes of an entity can become surfaces that the particles do not go through.
 * @param registry Registry of the entity.
 * @param entity Entity to check.
 * @return True if the entity is a mesh node without a MeshCollider.
 */
[[nodiscard]] bool CanAddMeshCollider(const entt::registry& registry, entt::entity entity);

#pragma endregion

}
