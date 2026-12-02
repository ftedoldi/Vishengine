#pragma once

#include "Components/Physics/ParticleBody.h"
#include "Physics/ParticleSolver.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

#include <vector>

// Simulates the objects made of particles (Rope) with a ParticleSolver, in the fixed steps of FrameTime: the particles are not entities,
// the objects are, and their ParticleBody says where their particles are. It runs before TransformSystem, so it reads where the
// entities are with TransformUtils::ComputeWorldTransform().
// A class for the solver, which it keeps, and for the bodies to free: collected when a ParticleBody goes (a registry binding, see
// RegistryBindings: bookkeeping only), freed in the next update.
// reads: Rope, RelativeTransform, Relationship, FrameTime (resource), PhysicsSettings (resource)
// writes: ParticleBody, DebugLines (resource)
class PhysicsSystem {
public:
    explicit PhysicsSystem(entt::registry& registry);

    ~PhysicsSystem();

    PhysicsSystem(const PhysicsSystem&) = delete("connected to the signals of the registry by its address");
    PhysicsSystem& operator=(const PhysicsSystem&) = delete("connected to the signals of the registry by its address");
    PhysicsSystem(PhysicsSystem&&) = delete("connected to the signals of the registry by its address");
    PhysicsSystem& operator=(PhysicsSystem&&) = delete("connected to the signals of the registry by its address");

    void Update(entt::registry& registry);

    // Read only: for the tests and the tools.
    [[nodiscard]] const ParticleSolver& GetSolver() const { return _solver; }

private:
    void _onBodyDestroyed(entt::registry& registry, entt::entity entity);

    void _makeRopes(entt::registry& registry);

    // The fixed particles go where their entities are.
    void _moveAnchors(const entt::registry& registry);

    void _drawConstraints(entt::registry& registry, float alpha) const;

    entt::registry& _registry;

    ParticleSolver _solver{};

    // Where the origin of the solver is, in the world.
    glm::vec3 _origin{0.f};

    // Where the particles were before the last step. What is drawn is between there and where they are (see FrameTime::FixedStepAlpha), so
    // that the motion is smooth when the frames and the steps do not line up.
    std::vector<glm::vec3> _previousPositions{};

    // Of the entities destroyed since the last update.
    std::vector<ParticleBody> _destroyedBodies{};
};
