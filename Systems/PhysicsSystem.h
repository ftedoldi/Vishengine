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

class GpuParticleSolver;

// Simulates the objects made of particles (Rope, Cloth, LooseParticles) in the fixed steps of FrameTime, against the planes of the
// PlaneColliders: the particles are not entities, the objects are, and their ParticleBody says where their particles are. It runs
// before TransformSystem, so it reads where the entities are with TransformUtils::ComputeWorldTransform().
// The fixed particles of an object (the end of a rope, the pins of a cloth) are its anchors: they follow its entity.
// Two solvers. The one on the CPU, which the system keeps, simulates what collides with other particles. The one on the GPU, when the
// system is given one, simulates the ropes and the cloths, which there touch the planes and no other particle (see GpuParticleSolver):
// without it they are on the CPU too, and collide with the others.
// A class for the solver, and for the bodies to free: collected when a ParticleBody goes (a registry binding, see RegistryBindings:
// bookkeeping only), freed in the next update.
// reads: Rope, Cloth, LooseParticles, PlaneCollider, RelativeTransform, Relationship, FrameTime (resource), PhysicsSettings (resource)
// writes: ParticleBody, ClothShapes (resource), DebugLines (resource)
class PhysicsSystem {
public:
    // gpuSolver: may be null. It must outlive the system, and only the system adds to it.
    explicit PhysicsSystem(entt::registry& registry, GpuParticleSolver* gpuSolver = nullptr);

    ~PhysicsSystem();

    PhysicsSystem(const PhysicsSystem&) = delete("connected to the signals of the registry by its address");
    PhysicsSystem& operator=(const PhysicsSystem&) = delete("connected to the signals of the registry by its address");
    PhysicsSystem(PhysicsSystem&&) = delete("connected to the signals of the registry by its address");
    PhysicsSystem& operator=(PhysicsSystem&&) = delete("connected to the signals of the registry by its address");

    void Update(entt::registry& registry);

    // The one on the CPU. Read only: for the tests and the tools.
    [[nodiscard]] const ParticleSolver& GetSolver() const { return _solver; }

private:
    // A fixed particle of an object, which follows its entity: where it is in the space of the entity, without its scale. Written when
    // the object is made, so that changing its description afterwards moves nothing.
    struct Anchor {
        entt::entity Entity{entt::null};
        uint32_t Particle{};
        glm::vec3 LocalPosition{};
    };

    // What the system remembers of the objects of one of its solvers.
    struct Bodies {
        // The ones of an object are one after the other.
        std::vector<Anchor> Anchors{};

        // Where the particles were before the last step. What is drawn is between there and where they are (see
        // FrameTime::FixedStepAlpha), so that the motion is smooth when the frames and the steps do not line up.
        std::vector<glm::vec3> PreviousPositions{};

        // Of the entities destroyed since the last update.
        std::vector<ParticleBody> Destroyed{};
    };

    // What is drawn of the particles of one solver.
    struct DrawnParticles {
        std::span<const glm::vec3> Positions{};
        std::span<const glm::vec3> PreviousPositions{};
        std::span<const float> Radii{};
        std::span<const DistanceConstraint> Constraints{};
    };

    void _onBodyDestroyed(entt::registry& registry, entt::entity entity);

    void _makeRopes(entt::registry& registry);

    void _makeCloths(entt::registry& registry);

    void _makeLooseParticles(entt::registry& registry);

    // Adds the particles and the constraints of an object to one of the solvers, and its ParticleBody to entity. positions: in the
    // space of the entity, which is at world; the fixed ones (inverse mass 0) become its anchors. The constraints refer to the
    // particles by their index in positions. collision: an object whose particles do not collide with each other goes to the solver
    // on the GPU, when there is one.
    void _addBody(entt::registry& registry, entt::entity entity, const Transform& world, std::span<const glm::vec3> positions,
                  std::span<const float> inverseMasses, ParticleCollision collision, std::span<const DistanceConstraint> constraints);

    template<typename Solver>
    void _addBodyTo(Solver& solver, Bodies& bodies, bool isOnGpu, entt::registry& registry, entt::entity entity, const Transform& world,
                    std::span<const glm::vec3> positions, std::span<const float> inverseMasses, ParticleCollision collision,
                    std::span<const DistanceConstraint> constraints);

    // Frees the particles and the constraints of the destroyed entities.
    template<typename Solver>
    void _freeDestroyed(Solver& solver, Bodies& bodies);

    // The planes go where their entities are, during the next step: what they meet on the way gets their motion.
    void _placePlanes(const entt::registry& registry);

    // The anchors go where their entities are.
    template<typename Solver>
    void _moveAnchors(const entt::registry& registry, Solver& solver, const Bodies& bodies) const;

    // What is drawn of the solver on the GPU, read back from it. Only when there is one.
    [[nodiscard]] DrawnParticles _readGpuParticles();

    // Where the particles of the cloths are drawn, for who draws them: see ClothShapes.
    void _writeClothShapes(entt::registry& registry, const DrawnParticles& particles, const DrawnParticles& gpuParticles, float alpha) const;

    void _drawDebugLines(entt::registry& registry, const DrawnParticles& particles, const DrawnParticles& gpuParticles, float alpha) const;

    entt::registry& _registry;

    ParticleSolver _solver{};

    Bodies _bodies{};

    // Null when the system was not given one.
    GpuParticleSolver* _gpuSolver{};

    Bodies _gpuBodies{};

    // The previous positions of the solver on the GPU were not kept in the last update, in which nobody drew its particles: reading
    // them waits for the GPU.
    bool _areGpuPreviousPositionsStale{false};

    // Where the origin of the solvers is, in the world.
    glm::vec3 _origin{0.f};

    // In the space of the solvers, with the PlaneCollider each comes from. Kept from frame to frame to avoid allocations, as the scratch
    // memory of the bodies made.
    std::vector<Plane> _planes{};

    std::vector<entt::entity> _planeEntities{};

    std::vector<entt::entity> _foundPlaneEntities{};

    std::vector<Plane> _planeStarts{};

    std::vector<glm::vec3> _bodyPositions{};

    std::vector<float> _bodyInverseMasses{};

    std::vector<DistanceConstraint> _bodyConstraints{};
};
