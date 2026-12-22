#pragma once

#include "AssetStores/MeshStore.h"
#include "Components/Physics/ParticleBody.h"
#include "Core/Physics/DescriptionChanges.h"
#include "Core/Physics/ParticleObjects.h"
#include "Core/Physics/ParticleShapes.h"
#include "Core/Physics/SceneColliders.h"
#include "Physics/Particles/ParticleSolver.h"
#include "Resources/PhysicsState.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

#include <optional>
#include <vector>

/**
 * \brief Simulates the ropes, the cloths and the loose particles that are not effects, in fixed steps, and publishes
 *  where they and the colliders are, for the game and for the effects. Before TransformSystem. See Docs/Physics.md.
 */
// reads: Rope, Cloth, LooseParticles, PhysicsEffectTag, PlaneCollider, SphereCollider, BoxCollider, CapsuleCollider, MeshCollider, MeshNode, Mesh,
//        RelativeTransform, Relationship, FrameTime (resource), PhysicsSettings (resource)
// writes: ParticleBody, ClothShapes (resource), PhysicsState (resource), PhysicsColliders (resource)
class PhysicsSystem {
public:
    /**
     * \brief Makes the system, which from now on follows the changes of the registry.
     * \param registry The registry of the scene. It outlives the system.
     * \param meshes The store of the meshes, for the mesh colliders, which stop nothing when it is null. It outlives
     *  the system.
     */
    explicit PhysicsSystem(entt::registry& registry, const MeshStore* meshes = nullptr);

    ~PhysicsSystem();

    PhysicsSystem(const PhysicsSystem&) = delete("connected to the signals of the registry by its address");

    PhysicsSystem& operator=(const PhysicsSystem&) = delete("connected to the signals of the registry by its address");

    PhysicsSystem(PhysicsSystem&&) = delete("connected to the signals of the registry by its address");

    PhysicsSystem& operator=(PhysicsSystem&&) = delete("connected to the signals of the registry by its address");

    /**
     * \brief Makes the objects that are new or whose description changed, then the steps of this frame, and says where
     *  their particles are to be drawn.
     * \param registry The registry of the scene.
     */
    void Update(entt::registry& registry);

    /**
     * \brief Gives the solver that simulates the objects. For the tests and the tools.
     * \return The solver. It lives as long as the system.
     */
    [[nodiscard]] const ParticleSolver& GetSolver() const;

private:
    // Its particles are freed in the next update.
    void _onBodyDestroyed(entt::registry& registry, entt::entity entity);

    // The particles stay where they are in the world.
    void _moveOrigin(glm::vec3 origin);

    // The ones that are gone, and the ones that are to be made again.
    void _removeObjects(entt::registry& registry);

    void _makeObjects(entt::registry& registry);

    // Nothing when there is no shape: the description is not of something that can be made.
    void _makeObject(entt::registry& registry, entt::entity entity, const std::optional<ParticleShape>& shape);

    void _writeClothShapes(entt::registry& registry, const PhysicsState& state) const;

    entt::registry& _registry;

    DescriptionChanges _changes;

    // Since the last update.
    std::vector<ParticleBody> _destroyed{};

    ParticleSolver _solver{};

    ParticleObjects _objects{};

    SceneColliders _colliders;

    // Before the last step: what is drawn is between these and the current ones.
    std::vector<glm::vec3> _previousPositions{};

    // In the world.
    glm::vec3 _origin{0.f};
};
