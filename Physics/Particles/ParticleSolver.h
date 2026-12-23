#pragma once

#include "DataStructures/Plane.h"
#include "DataStructures/RangeAllocator.h"
#include "Physics/Colliders/MovingPlanes.h"
#include "Physics/Colliders/MovingSolids.h"
#include "Physics/Colliders/Solid.h"
#include "Physics/Constraints/ColoredConstraints.h"
#include "Physics/Constraints/DistanceConstraint.h"
#include "Physics/Contacts/ContactFinder.h"
#include "Physics/Contacts/ContactSolver.h"
#include "Physics/Particles/ParticleArrays.h"
#include "Physics/Particles/ParticleCollision.h"
#include "Physics/Particles/ParticleRange.h"
#include "Physics/Particles/ParticleSolverSettings.h"
#include "Threading/ThreadPool.h"

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief Simulates particles on the CPU, with the constraints that link them and their contacts with each other,
 *  planes and solids. Keep them within a few hundred meters of the origin of the solver. See Docs/Physics.md.
 */
class ParticleSolver {
public:
    /**
     * \brief Makes a solver with nothing to simulate.
     * \param settings How the particles are simulated.
     * \param threadPool The threads that share the large loops, null to do everything in the calling thread. The motion
     *  is the same in both cases. It outlives the solver.
     */
    explicit ParticleSolver(ParticleSolverSettings settings = {}, ThreadPool* threadPool = nullptr);

#pragma region Particles

    /**
     * \brief Adds an object: particles that are at rest where they are put.
     * \param positions Where the particles are, in the space of the solver. At least one.
     * \param inverseMasses 1 / the mass of each particle, in 1/kg, and 0 for a fixed particle. As many as the
     *  positions.
     * \param collision How the particles collide.
     * \return The places of the particles, in the order of the positions.
     */
    [[nodiscard]] ParticleRange AddParticles(std::span<const glm::vec3> positions, std::span<const float> inverseMasses, ParticleCollision collision = {});

    /**
     * \brief Removes an object. Its places are used again for the next ones.
     * \param particles The places that AddParticles() gave to the object. No constraint is on them any more.
     */
    void RemoveParticles(ParticleRange particles);

    /**
     * \brief Adds a particle that collides with everything.
     * \param position Where the particle is, in the space of the solver.
     * \param mass The mass of the particle, in kilograms, more than 0.
     * \param radius The radius of the particle, in meters, 0 if it does not collide.
     * \return The index of the particle.
     */
    [[nodiscard]] uint32_t AddParticle(glm::vec3 position, float mass, float radius = 0.f);

    /**
     * \brief Adds a particle that nothing pushes, such as the point a rope hangs from.
     * \param position Where the particle is, in the space of the solver.
     * \param radius The radius of the particle, in meters, 0 if it does not collide.
     * \return The index of the particle.
     */
    [[nodiscard]] uint32_t AddFixedParticle(glm::vec3 position, float radius = 0.f);

#pragma endregion

#pragma region Constraints

    /**
     * \brief Adds constraints, which keep particles at a distance.
     * \param constraints The constraints. Their particles exist.
     * \return The places of the constraints, in the same order.
     */
    [[nodiscard]] ConstraintRange AddDistanceConstraints(std::span<const DistanceConstraint> constraints);

    /**
     * \brief Removes constraints. Their places are used again for the next ones.
     * \param constraints The places that AddDistanceConstraints() gave to the constraints.
     */
    void RemoveDistanceConstraints(ConstraintRange constraints);

    /**
     * \brief Adds a constraint, which keeps two particles at a distance.
     * \param constraint The constraint. Its particles exist.
     * \return The index of the constraint.
     */
    uint32_t AddDistanceConstraint(DistanceConstraint constraint);

    /**
     * \brief Adds a constraint that keeps two particles at the distance they are now.
     * \param first The index of a particle.
     * \param second The index of the other particle.
     * \param compliance How much the constraint gives, in meters per newton: 0 is a rigid rod.
     * \return The index of the constraint.
     */
    uint32_t AddDistanceConstraint(uint32_t first, uint32_t second, float compliance = 0.f);

#pragma endregion

#pragma region Colliders

    /**
     * \brief Replaces the planes. They are there at once: the particles that are then behind them are taken out, not
     *  thrown.
     * \param planes The planes, in the space of the solver. The particles stay on the side that the normals point to.
     */
    void SetPlanes(std::span<const Plane> planes);

    /**
     * \brief Sends a plane somewhere. It gets there during the next step, so that the particles it meets get its
     *  motion.
     * \param plane The index of the plane, in the order they were set.
     * \param target Where the plane goes, in the space of the solver. When it turns by a right angle or more it is
     *  there at once.
     */
    void MovePlane(uint32_t plane, const Plane& target);

    /**
     * \brief Replaces the solids. They are there at once: the particles that are then inside are taken out, not
     *  thrown.
     * \param solids The solids, in the space of the solver.
     */
    void SetSolids(std::span<const Solid> solids);

    /**
     * \brief Sends a solid somewhere. It gets there during the next step, so that the particles it meets get its
     *  motion.
     * \param solid The index of the solid, in the order they were set.
     * \param target Where the solid goes, in the space of the solver. When its shape is another one it changes at
     *  once.
     */
    void MoveSolid(uint32_t solid, const Solid& target);

#pragma endregion

    /**
     * \brief Simulates the particles for a time. What was sent somewhere is there at the end.
     * \param deltaSeconds The time that passes, in seconds. With 0, or without substeps, nothing moves, and the fixed
     *  particles that were sent somewhere have to be sent again.
     */
    void Step(float deltaSeconds);

#pragma region Moving particles

    /**
     * \brief Changes the velocity of a particle. It does nothing to a fixed one.
     * \param particle The index of the particle.
     * \param velocity The new velocity, in meters per second.
     */
    void SetVelocity(uint32_t particle, glm::vec3 velocity);

    /**
     * \brief Sends a fixed particle somewhere. It gets there during the next step, so that what it holds is pulled at
     *  its velocity.
     * \param particle The index of the fixed particle.
     * \param position Where the particle goes, in the space of the solver.
     */
    void MoveFixedParticle(uint32_t particle, glm::vec3 position);

    /**
     * \brief Turns the particles of an object and moves them, with their velocities: a teleport of the whole object,
     *  not a motion.
     * \param particles The particles to carry. The fixed ones are sent somewhere after this, not before.
     * \param pivot The point that the particles turn around, in the space of the solver.
     * \param rotation How the particles turn.
     * \param translation How far the particles go once they are turned, in meters.
     */
    void CarryParticles(ParticleRange particles, glm::vec3 pivot, glm::quat rotation, glm::vec3 translation);

    /**
     * \brief Puts a particle somewhere at once: a teleport, not a motion. It keeps its velocity.
     * \param particle The index of the particle.
     * \param position Where the particle is put, in the space of the solver.
     */
    void SetPosition(uint32_t particle, glm::vec3 position);

    /**
     * \brief Moves all the particles and the colliders, with the places they are sent to, e.g. when the origin of the
     *  solver changes.
     * \param offset How far they go, in meters.
     */
    void Translate(glm::vec3 offset);

#pragma endregion

#pragma region Getters

    /**
     * \brief Tells where the planes are now.
     * \return The planes, in the space of the solver, in the order they were set.
     */
    [[nodiscard]] std::span<const Plane> GetPlanes() const;

    /**
     * \brief Tells where the solids are now.
     * \return The solids, in the space of the solver, in the order they were set.
     */
    [[nodiscard]] std::span<const Solid> GetSolids() const;

    /**
     * \brief Tells how far apart two particles are.
     * \param first The index of a particle.
     * \param second The index of the other particle.
     * \return The distance between their centers, in meters.
     */
    [[nodiscard]] float GetDistance(uint32_t first, uint32_t second) const;

    /**
     * \brief Tells where the particles are.
     * \return The position of each place, also of the free ones, in the space of the solver. Valid until particles are
     *  added.
     */
    [[nodiscard]] std::span<const glm::vec3> GetPositions() const;

    /**
     * \brief Tells how the particles move.
     * \return The velocity of each place, also of the free ones, in meters per second. Valid until particles are
     *  added.
     */
    [[nodiscard]] std::span<const glm::vec3> GetVelocities() const;

    /**
     * \brief Tells how large the particles are.
     * \return The radius of each place, in meters, 0 for the ones that do not collide and the free ones. Valid until
     *  particles are added.
     */
    [[nodiscard]] std::span<const float> GetRadii() const;

    /**
     * \brief Tells how many pairs of particles might have touched each other in the last step.
     * \return The number of the pairs, not only of the ones that did touch.
     */
    [[nodiscard]] std::size_t GetContactPairCount() const;

    /**
     * \brief Tells how many particles looked for others to touch in the last step.
     * \return The number of the particles. The ones that only had their own object to touch are not counted.
     */
    [[nodiscard]] std::size_t GetSearchedParticleCount() const;

    /**
     * \brief Tells which constraints there are.
     * \return The constraint of each place. In a free place there is one that does nothing. Valid until constraints
     *  are added.
     */
    [[nodiscard]] std::span<const DistanceConstraint> GetDistanceConstraints() const;

    /**
     * \brief Tells the colors of the constraints: two of a color do not move the same particle, but for
     *  VE::Constraint::SerialColor.
     * \return The color of each place, VE::Constraint::NoColor for the constraints between two fixed particles and the
     *  free places.
     */
    [[nodiscard]] std::span<const uint8_t> GetConstraintColors() const;

    /**
     * \brief Tells how many colors the constraints have.
     * \return One more than the largest color of a constraint, 0 when no constraint has one.
     */
    [[nodiscard]] uint32_t GetConstraintColorCount() const;

    /**
     * \brief Tells how much the particles move when they are pushed.
     * \return 1 / the mass of each place, in 1/kg, 0 for the fixed particles and the free places. Valid until
     *  particles are added.
     */
    [[nodiscard]] std::span<const float> GetInverseMasses() const;

    /**
     * \brief Tells how many places for particles there are.
     * \return The number of the places, used and free.
     */
    [[nodiscard]] std::size_t GetParticleCount() const;

    /**
     * \brief Tells where the places in use end.
     * \return One past the last place that holds a particle, 0 when there are none. The places from here on are free.
     */
    [[nodiscard]] std::size_t GetUsedParticleEnd() const;

    /**
     * \brief Tells how the particles are simulated.
     * \return The settings.
     */
    [[nodiscard]] const ParticleSolverSettings& GetSettings() const;

#pragma endregion

    /**
     * \brief Changes how the particles are simulated, from the next step on.
     * \param settings The new settings.
     */
    void SetSettings(ParticleSolverSettings settings);

private:
    [[nodiscard]] uint32_t _allocateParticles(uint32_t count);

    void _integrate(float substepSeconds);

    // The particles from begin to end, excluded.
    void _integrateChunk(std::size_t begin, std::size_t end, float substepSeconds);

    void _solveDistanceConstraints(float substepSeconds);

    // One after the other.
    void _solveInOrder(std::span<const DistanceConstraint> constraints, float substepSeconds);

    // direction: from the second to the first.
    void _push(uint32_t first, uint32_t second, glm::vec3 direction, float deltaLambda);

    void _updateVelocities(float substepSeconds);

    ParticleSolverSettings _settings{};

    // Null: everything runs in the calling thread.
    ThreadPool* _threadPool{};

    std::vector<FixedParticleMove> _fixedParticleMoves{};

    ParticleArrays _particles{};

    uint32_t _nextGroup{1};

    // The objects that are kept out of themselves.
    std::vector<ParticleRange> _selfObjects{};

    MovingPlanes _planes{};

    MovingSolids _solids{};

    ContactFinder _contactFinder;

    ContactSolver _contactSolver;

    ColoredConstraints _constraints{};

    // The used places of _particles.
    RangeAllocator _particleRanges{};
};
