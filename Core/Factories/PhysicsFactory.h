#pragma once

#include "Components/Physics/BoxCollider.h"
#include "Components/Physics/CapsuleCollider.h"
#include "Components/Physics/Cloth.h"
#include "Components/Physics/LooseParticles.h"
#include "Components/Physics/MeshCollider.h"
#include "Components/Physics/Rope.h"
#include "Components/Physics/SphereCollider.h"

#include <entt/entt.hpp>

/**
 * \brief The only place that knows which components a simulated object is made of. The simulation has the object from
 *  its next update. The box that a mesh node is picked with stays the one of its meshes.
 */
namespace PhysicsFactory {

#pragma region Particle objects

/**
 * \brief Tells whether an entity can become an object made of particles. An entity is one of them at the most.
 * \param registry The registry of the scene.
 * \param entity The entity.
 * \return False when the entity already is a rope, a cloth or a block of loose particles.
 */
[[nodiscard]] bool CanAddParticleObject(const entt::registry& registry, entt::entity entity);

/**
 * \brief Tells whether an entity can become an effect: see PhysicsEffectTag.
 * \param registry The registry of the scene.
 * \param entity The entity.
 * \return True when the entity is an object made of particles and is not an effect yet.
 */
[[nodiscard]] bool CanAddEffect(const entt::registry& registry, entt::entity entity);

/**
 * \brief Makes an entity a rope that hangs from it, with a small box to pick it with if it has none.
 * \param registry The registry of the scene.
 * \param entity The entity that the rope hangs from. One without a transform gets one at the origin.
 * \param rope What the rope is like.
 */
void AddRope(entt::registry& registry, entt::entity entity, const Rope& rope = {});

/**
 * \brief Makes an entity a cloth held by it, with a small box to pick it with if it has none.
 * \param registry The registry of the scene.
 * \param entity The entity that holds the cloth. One without a transform gets one at the origin.
 * \param cloth What the cloth is like.
 */
void AddCloth(entt::registry& registry, entt::entity entity, const Cloth& cloth = {});

/**
 * \brief Makes an entity a block of loose particles around it, with a small box to pick it with if it has
 *  none.
 * \param registry The registry of the scene.
 * \param entity The entity in the middle of the block. One without a transform gets one at the origin.
 * \param particles What the block is like.
 */
void AddLooseParticles(entt::registry& registry, entt::entity entity, const LooseParticles& particles = {});

#pragma endregion

#pragma region Colliders

/**
 * \brief Makes an entity a plane that the particles do not go through: see PlaneCollider.
 * \param registry The registry of the scene.
 * \param entity The entity that the plane goes through. One without a transform gets one at the origin.
 */
void AddPlaneCollider(entt::registry& registry, entt::entity entity);

/**
 * \brief Makes an entity a sphere that the particles do not go into, or changes the one it has. The box that it
 *  is picked with holds all its colliders.
 * \param registry The registry of the scene.
 * \param entity The entity in the center of the sphere. One without a transform gets one at the origin.
 * \param sphere What the sphere is like.
 */
void AddSphereCollider(entt::registry& registry, entt::entity entity, const SphereCollider& sphere = {});

/**
 * \brief Makes an entity a box that the particles do not go into, or changes the one it has. The box that it is
 *  picked with holds all its colliders.
 * \param registry The registry of the scene.
 * \param entity The entity in the center of the box. One without a transform gets one at the origin.
 * \param box What the box is like.
 */
void AddBoxCollider(entt::registry& registry, entt::entity entity, const BoxCollider& box = {});

/**
 * \brief Makes an entity a capsule that the particles do not go into, or changes the one it has. The box that it
 *  is picked with holds all its colliders.
 * \param registry The registry of the scene.
 * \param entity The entity in the center of the capsule. One without a transform gets one at the origin.
 * \param capsule What the capsule is like.
 */
void AddCapsuleCollider(entt::registry& registry, entt::entity entity, const CapsuleCollider& capsule = {});

/**
 * \brief Tells whether the meshes of an entity can become surfaces that the particles do not go through.
 * \param registry The registry of the scene.
 * \param entity The entity.
 * \return True when the entity is a mesh node, or gets its meshes from a ModelNode, and has no MeshCollider.
 */
[[nodiscard]] bool CanAddMeshCollider(const entt::registry& registry, entt::entity entity);

/**
 * \brief Makes the meshes of an entity surfaces that the particles do not go through: see MeshCollider.
 * \param registry The registry of the scene.
 * \param entity A mesh node, or an entity that becomes one before the physics is updated.
 */
void AddMeshCollider(entt::registry& registry, entt::entity entity);

/**
 * \brief Takes the sphere that the particles do not go into away from an entity. The box that it is picked with holds
 *  the colliders that are left, and is a small one around it when there are none.
 * \param registry The registry of the scene.
 * \param entity The entity in the center of the sphere.
 */
void RemoveSphereCollider(entt::registry& registry, entt::entity entity);

/**
 * \brief Takes the box that the particles do not go into away from an entity. The box that it is picked with holds
 *  the colliders that are left, and is a small one around it when there are none.
 * \param registry The registry of the scene.
 * \param entity The entity in the center of the box.
 */
void RemoveBoxCollider(entt::registry& registry, entt::entity entity);

/**
 * \brief Takes the capsule that the particles do not go into away from an entity. The box that it is picked with holds
 *  the colliders that are left, and is a small one around it when there are none.
 * \param registry The registry of the scene.
 * \param entity The entity in the center of the capsule.
 */
void RemoveCapsuleCollider(entt::registry& registry, entt::entity entity);

#pragma endregion

}
