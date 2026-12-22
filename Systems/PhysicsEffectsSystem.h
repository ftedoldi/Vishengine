#pragma once

#include "Components/Physics/EffectBody.h"
#include "Core/Physics/DescriptionChanges.h"
#include "Core/Physics/ParticleObjects.h"
#include "Core/Physics/ParticleShapes.h"
#include "Physics/Gpu/GpuParticleSolver.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

#include <optional>
#include <vector>

/**
 * \brief Simulates the ropes, the cloths and the loose particles that are effects, only to be seen, in fixed steps, on
 *  the GPU, against the colliders that PhysicsSystem published. It runs after it. See Docs/Physics.md.
 */
// reads: Rope, Cloth, LooseParticles, PhysicsEffectTag, RelativeTransform, Relationship, FrameTime (resource), PhysicsSettings (resource),
//        PhysicsColliders (resource)
// writes: EffectBody, PhysicsEffectsState (resource)
class PhysicsEffectsSystem {
public:
    /**
     * \brief Makes the system, which from now on follows the changes of the registry.
     * \param registry The registry of the scene. It outlives the system.
     * \param solver Simulates the effects. It outlives the system, and nothing else adds to it.
     */
    PhysicsEffectsSystem(entt::registry& registry, GpuParticleSolver& solver);

    ~PhysicsEffectsSystem();

    PhysicsEffectsSystem(const PhysicsEffectsSystem&) = delete("connected to the signals of the registry by its address");

    PhysicsEffectsSystem& operator=(const PhysicsEffectsSystem&) = delete("connected to the signals of the registry by its address");

    PhysicsEffectsSystem(PhysicsEffectsSystem&&) = delete("connected to the signals of the registry by its address");

    PhysicsEffectsSystem& operator=(PhysicsEffectsSystem&&) = delete("connected to the signals of the registry by its address");

    /**
     * \brief Makes the effects that are new or whose description changed, then the steps of this frame, and says where
     *  their particles are. It does not wait for the GPU.
     * \param registry The registry of the scene.
     */
    void Update(entt::registry& registry);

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

    // alpha: how far from the step before the last to the last one the particles are drawn.
    void _writeState(entt::registry& registry, float alpha) const;

    entt::registry& _registry;

    DescriptionChanges _changes;

    // Since the last update.
    std::vector<EffectBody> _destroyed{};

    GpuParticleSolver& _solver;

    ParticleObjects _objects{};

    // In the world.
    glm::vec3 _origin{0.f};
};
