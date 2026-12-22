#pragma once

#include "Components/Physics/EffectBody.h"
#include "Core/Physics/ParticleObjects.h"
#include "Core/Physics/StaleBodies.h"
#include "Physics/Gpu/GpuParticleSolver.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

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
    // The particles stay where they are in the world.
    void _moveOrigin(glm::vec3 origin);

    // alpha: how far from the step before the last to the last one the particles are drawn.
    void _writeState(entt::registry& registry, float alpha) const;

    entt::registry& _registry;

    // Of the effects that are gone, and of the ones to be made again.
    StaleBodies<EffectBody> _staleBodies;

    GpuParticleSolver& _solver;

    ParticleObjects _objects{};

    // In the world.
    glm::vec3 _origin{0.f};
};
