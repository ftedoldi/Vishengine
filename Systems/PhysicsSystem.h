#pragma once

#include "Components/Physics/ParticleBody.h"
#include "Coordinates/Transform.h"
#include "DataStructures/Plane.h"
#include "Physics/ParticleSolver.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <span>
#include <vector>

// Simulates the objects made of particles (Rope, Cloth, LooseParticles) with a ParticleSolver, in the fixed steps of FrameTime, against the
// planes of the PlaneColliders: the particles are not entities, the objects are, and their ParticleBody says where their particles are. It
// runs before TransformSystem, so it reads where the entities are with TransformUtils::ComputeWorldTransform().
// The fixed particles of an object (the end of a rope, the pins of a cloth) are its anchors: they follow its entity.
// A class for the solver, which it keeps, and for the bodies to free: collected when a ParticleBody goes (a registry binding, see
// RegistryBindings: bookkeeping only), freed in the next update.
// reads: Rope, Cloth, LooseParticles, PlaneCollider, RelativeTransform, Relationship, FrameTime (resource), PhysicsSettings (resource)
// writes: ParticleBody, ClothShapes (resource), DebugLines (resource)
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

    void _makeCloths(entt::registry& registry);

    void _makeLooseParticles(entt::registry& registry);

    // Adds the particles and the constraints of an object to the solver, and its ParticleBody to entity. positions: in the space of the
    // entity, which is at world; the fixed ones (inverse mass 0) become its anchors. The constraints refer to the particles by their
    // index in positions.
    void _addBody(entt::registry& registry, entt::entity entity, const Transform& world, std::span<const glm::vec3> positions,
                  std::span<const float> inverseMasses, ParticleCollision collision, std::span<const DistanceConstraint> constraints);

    // The planes go where their entities are, during the next step: what they meet on the way gets their motion.
    void _placePlanes(const entt::registry& registry);

    // The anchors go where their entities are.
    void _moveAnchors(const entt::registry& registry);

    // Where the particles of the cloths are drawn, for who draws them: see ClothShapes.
    void _writeClothShapes(entt::registry& registry, float alpha) const;

    void _drawDebugLines(entt::registry& registry, float alpha) const;

    entt::registry& _registry;

    ParticleSolver _solver{};

    // Where the origin of the solver is, in the world.
    glm::vec3 _origin{0.f};

    // Where the particles were before the last step. What is drawn is between there and where they are (see FrameTime::FixedStepAlpha), so
    // that the motion is smooth when the frames and the steps do not line up.
    std::vector<glm::vec3> _previousPositions{};

    // A fixed particle of an object, which follows its entity: where it is in the space of the entity, without its scale. Written when
    // the object is made, so that changing its description afterwards moves nothing.
    struct Anchor {
        entt::entity Entity{entt::null};
        uint32_t Particle{};
        glm::vec3 LocalPosition{};
    };

    // The ones of an object are one after the other.
    std::vector<Anchor> _anchors{};

    // Of the entities destroyed since the last update.
    std::vector<ParticleBody> _destroyedBodies{};

    // In the space of the solver, with the PlaneCollider each comes from. Kept from frame to frame to avoid allocations, as the scratch
    // memory of the bodies made.
    std::vector<Plane> _planes{};

    std::vector<entt::entity> _planeEntities{};

    std::vector<entt::entity> _foundPlaneEntities{};

    std::vector<Plane> _planeStarts{};

    std::vector<glm::vec3> _bodyPositions{};

    std::vector<float> _bodyInverseMasses{};

    std::vector<DistanceConstraint> _bodyConstraints{};
};
