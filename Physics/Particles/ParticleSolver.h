#pragma once

#include "DataStructures/Plane.h"
#include "DataStructures/RangeAllocator.h"
#include "Physics/Colliders/MovingPlanes.h"
#include "Physics/Colliders/MovingSolids.h"
#include "Physics/Constraints/ColoredConstraints.h"
#include "Physics/Contacts/ContactFinder.h"
#include "Physics/Contacts/ContactSolver.h"
#include "Physics/Particles/ParticleArrays.h"
#include "Physics/Particles/ParticleRange.h"
#include "Physics/Particles/ParticleSolverSettings.h"

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// How the particles of an object collide: each is a sphere.
struct ParticleCollision {
    // In meters. 0: the particles do not collide.
    float Radius{0.f};

    // Whether the particles of the object collide with each other, e.g. a block of marbles, not a rope.
    bool WithEachOther{false};

    // In meters, for an object whose particles do not collide with each other: how far apart the ones that are not next to each
    // other are kept, e.g. so that a cloth does not go through itself. 0: they go through each other. See Docs/Physics.md.
    float SelfDistance{0.f};
};

// Simulates particles linked by distance constraints with XPBD in substeps, on the CPU, with contacts between particles, planes
// and solids. See Docs/Physics.md.
class ParticleSolver {
public:
    explicit ParticleSolver(ParticleSolverSettings settings = {});

#pragma region Particles

    // Adds an object: contiguous particles. inverseMasses: 1 / kilograms, 0 for a fixed particle.
    [[nodiscard]] ParticleRange AddParticles(std::span<const glm::vec3> positions, std::span<const float> inverseMasses, ParticleCollision collision = {});

    // Remove their constraints first. Their places are reused.
    void RemoveParticles(ParticleRange particles);

    // mass: in kilograms, more than 0. radius: 0 if it does not collide. Returns its index.
    [[nodiscard]] uint32_t AddParticle(glm::vec3 position, float mass, float radius = 0.f);

    // E.g. the point a rope hangs from.
    [[nodiscard]] uint32_t AddFixedParticle(glm::vec3 position, float radius = 0.f);

#pragma endregion

#pragma region Constraints

    // The particles must exist.
    [[nodiscard]] ConstraintRange AddDistanceConstraints(std::span<const DistanceConstraint> constraints);

    void RemoveDistanceConstraints(ConstraintRange constraints);

    // A single constraint. Returns its index.
    uint32_t AddDistanceConstraint(DistanceConstraint constraint);

    // Keeps two particles at the distance they are now.
    uint32_t AddDistanceConstraint(uint32_t first, uint32_t second, float compliance = 0.f);

#pragma endregion

#pragma region Colliders

    // The particles stay on the side the normals point to. Put there at once.
    void SetPlanes(std::span<const Plane> planes);

    // Goes to target during the next step, so the particles it meets get its motion.
    void MovePlane(uint32_t plane, const Plane& target);

    // Put there at once.
    void SetSolids(std::span<const Solid> solids);

    // Goes to target during the next step, so the particles it meets get its motion.
    void MoveSolid(uint32_t solid, const Solid& target);

#pragma endregion

    void Step(float deltaSeconds);

#pragma region Moving particles

    void SetVelocity(uint32_t particle, glm::vec3 velocity);

    // A fixed particle goes to position during the next step: what it holds is pulled at its velocity.
    void MoveFixedParticle(uint32_t particle, glm::vec3 position);

    // Turns them around pivot and moves them, with their velocities: a teleport of the whole object, not a motion.
    void CarryParticles(ParticleRange particles, glm::vec3 pivot, glm::quat rotation, glm::vec3 translation);

    // A teleport.
    void SetPosition(uint32_t particle, glm::vec3 position);

    // Moves everything by offset, e.g. when the origin of the solver changes.
    void Translate(glm::vec3 offset);

#pragma endregion

#pragma region Getters

    [[nodiscard]] std::span<const Plane> GetPlanes() const;

    [[nodiscard]] std::span<const Solid> GetSolids() const;

    [[nodiscard]] float GetDistance(uint32_t first, uint32_t second) const;

    // Also of the free places.
    [[nodiscard]] std::span<const glm::vec3> GetPositions() const;

    [[nodiscard]] std::span<const glm::vec3> GetVelocities() const;

    [[nodiscard]] std::span<const float> GetRadii() const;

    // Of the last step.
    [[nodiscard]] std::size_t GetContactPairCount() const;

    // Of the last step.
    [[nodiscard]] std::size_t GetSearchedParticleCount() const;

    // Also of the free places.
    [[nodiscard]] std::span<const DistanceConstraint> GetDistanceConstraints() const;

    // See ColoredConstraints.
    [[nodiscard]] std::span<const uint8_t> GetConstraintColors() const;

    [[nodiscard]] uint32_t GetConstraintColorCount() const;

    // 0 for the fixed particles.
    [[nodiscard]] std::span<const float> GetInverseMasses() const;

    // Used and free places.
    [[nodiscard]] std::size_t GetParticleCount() const;

    [[nodiscard]] const ParticleSolverSettings& GetSettings() const;

#pragma endregion

    void SetSettings(ParticleSolverSettings settings);

private:
    [[nodiscard]] uint32_t _allocateParticles(uint32_t count);

    void _integrate(float substepSeconds);

    void _solveDistanceConstraints(float substepSeconds);

    // direction: from the second to the first.
    void _push(uint32_t first, uint32_t second, glm::vec3 direction, float deltaLambda);

    void _updateVelocities(float substepSeconds);

    ParticleSolverSettings _settings{};

    std::vector<FixedParticleMove> _fixedParticleMoves{};

    ParticleArrays _particles{};

    uint32_t _nextGroup{1};

    // The objects that are kept out of themselves.
    std::vector<ParticleRange> _selfObjects{};

    MovingPlanes _planes{};

    MovingSolids _solids{};

    ContactFinder _contactFinder{};

    ContactSolver _contactSolver{};

    ColoredConstraints _constraints{};

    // The used places of _particles.
    RangeAllocator _particleRanges{};
};
