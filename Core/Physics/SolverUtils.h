#pragma once

#include "Coordinates/Transform.h"
#include "Core/Physics/ParticleObjects.h"
#include "Core/Physics/ParticleShapes.h"
#include "DataStructures/Plane.h"
#include "Physics/Colliders/ColliderSet.h"
#include "Physics/Colliders/Solid.h"
#include "Physics/Constraints/DistanceConstraint.h"
#include "Physics/Particles/ParticleCollision.h"
#include "Physics/Particles/ParticleRange.h"
#include "Physics/Particles/ParticleSolverSettings.h"
#include "Resources/PhysicsColliders.h"
#include "Resources/PhysicsSettings.h"

#include <entt/entt.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <concepts>
#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief Simulates objects made of particles, in steps, against the colliders that it is given.
 * \tparam T The solver.
 */
template<typename T>
concept SolvesParticles = requires(T& solver, const T& constSolver, const std::span<const glm::vec3> positions, const std::span<const float> inverseMasses,
                                   const ParticleCollision collision, const std::span<const DistanceConstraint> constraints, const ParticleRange particles,
                                   const ConstraintRange links, const std::span<const Plane> planes, const Plane& plane, const std::span<const Solid> solids,
                                   const Solid& solid, const uint32_t index, const glm::vec3 vector, const glm::quat rotation,
                                   const ParticleSolverSettings& settings) {
    // The objects.
    { solver.AddParticles(positions, inverseMasses, collision) } -> std::same_as<ParticleRange>;
    { solver.AddDistanceConstraints(constraints) } -> std::same_as<ConstraintRange>;
    solver.RemoveParticles(particles);
    solver.RemoveDistanceConstraints(links);

    // The colliders: put there at once, or moved there during the next step.
    solver.SetPlanes(planes);
    solver.MovePlane(index, plane);
    solver.SetSolids(solids);
    solver.MoveSolid(index, solid);
    { constSolver.GetPlanes() } -> std::same_as<std::span<const Plane>>;
    { constSolver.GetSolids() } -> std::same_as<std::span<const Solid>>;

    // The steps.
    solver.SetSettings(settings);
    solver.CarryParticles(particles, vector, rotation, vector);
    solver.MoveFixedParticle(index, vector);
};

/**
 * \brief What the simulation and the effects do in the same way, each with its own solver. See Docs/Physics.md.
 */
namespace VE::SolverUtils {

/**
 * \brief Makes the settings of a solver.
 * \param settings How the physics simulates.
 * \param substeps In how many substeps the solver divides a step.
 * \return The settings of the solver.
 */
[[nodiscard]] ParticleSolverSettings MakeSettings(const PhysicsSettings& settings, uint32_t substeps);

#pragma region Objects

/**
 * \brief Adds an object to a solver, at rest where its entity is.
 * \tparam Body The component that says where the particles and the constraints of an entity are.
 * \tparam Solver The solver.
 * \param solver Where the particles are added.
 * \param objects The objects of the solver, to which this one is added too.
 * \param entity The entity of the object.
 * \param shape The particles that the object is made of.
 * \param world Where the entity is, in the world.
 * \param origin Where the origin of the solver is, in the world.
 * \return Where the particles and the constraints of the object are in the solver.
 */
template<typename Body, SolvesParticles Solver>
[[nodiscard]] Body AddObject(Solver& solver, ParticleObjects& objects, entt::entity entity, const ParticleShape& shape, const Transform& world,
                             glm::vec3 origin);

/**
 * \brief Takes objects away from a solver: their places are free for others.
 * \tparam Body The component that says where the particles and the constraints of an entity are.
 * \tparam Solver The solver.
 * \param solver Where the particles are.
 * \param objects The objects of the solver, which forgets these ones.
 * \param bodies Where the particles and the constraints of the objects are in the solver.
 */
template<typename Body, SolvesParticles Solver>
void RemoveObjects(Solver& solver, ParticleObjects& objects, const std::vector<Body>& bodies);

#pragma endregion

#pragma region Steps

/**
 * \brief Sends the colliders of a solver where they go in the next step. The ones it had before are replaced.
 * \tparam Solver The solver.
 * \param solver The solver.
 * \param colliders Where the colliders begin, and where they go, in the space of the solver.
 */
template<SolvesParticles Solver>
void MoveColliders(Solver& solver, const PhysicsColliders& colliders);

/**
 * \brief Has the objects follow their entities in the next step of a solver, and gives it the substeps that they need.
 * \tparam Solver The solver.
 * \param solver The solver. Its origin is the one of the settings.
 * \param objects The objects of the solver.
 * \param registry The registry of the scene.
 * \param settings How the physics simulates.
 * \param colliders Where the colliders are at the end of the step, in the space of the solver.
 */
template<SolvesParticles Solver>
void PrepareStep(Solver& solver, ParticleObjects& objects, const entt::registry& registry, const PhysicsSettings& settings, const ColliderSet& colliders);

#pragma endregion

}

#pragma region Objects

template<typename Body, SolvesParticles Solver>
Body VE::SolverUtils::AddObject(Solver& solver, ParticleObjects& objects, const entt::entity entity, const ParticleShape& shape, const Transform& world,
                                const glm::vec3 origin) {
    const auto particles{solver.AddParticles(VE::ParticleShapes::PlaceParticles(shape, world, origin), shape.InverseMasses, shape.Collision)};
    objects.Add(entity, shape, particles, world, origin);
    return {.Particles = particles, .Constraints = solver.AddDistanceConstraints(VE::ParticleShapes::LinkParticles(shape, particles.First))};
}

template<typename Body, SolvesParticles Solver>
void VE::SolverUtils::RemoveObjects(Solver& solver, ParticleObjects& objects, const std::vector<Body>& bodies) {
    for (const auto& body : bodies) {
        solver.RemoveDistanceConstraints(body.Constraints);
        solver.RemoveParticles(body.Particles);
        // Before their places are given to the particles of another object, which nothing holds.
        objects.Remove(body.Particles);
    }
}

#pragma endregion

#pragma region Steps

template<SolvesParticles Solver>
void VE::SolverUtils::MoveColliders(Solver& solver, const PhysicsColliders& colliders) {
    solver.SetPlanes(colliders.Starts.Planes);
    for (uint32_t plane{0}; plane < colliders.Targets.Planes.size(); ++plane) {
        solver.MovePlane(plane, colliders.Targets.Planes[plane]);
    }
    solver.SetSolids(colliders.Starts.Solids);
    for (uint32_t solid{0}; solid < colliders.Targets.Solids.size(); ++solid) {
        solver.MoveSolid(solid, colliders.Targets.Solids[solid]);
    }
}

template<SolvesParticles Solver>
void VE::SolverUtils::PrepareStep(Solver& solver, ParticleObjects& objects, const entt::registry& registry, const PhysicsSettings& settings,
                                  const ColliderSet& colliders) {
    // From where the solver has them: after the first step of a frame, they are already where they go.
    const auto substeps{objects.FindSubsteps(registry, settings, {.Planes = solver.GetPlanes(), .Solids = solver.GetSolids()}, colliders)};
    solver.SetSettings(MakeSettings(settings, substeps));

    const auto moves{objects.FindMoves(registry, colliders, settings.Origin, substeps)};
    for (const auto& [particles, pivot, rotation, translation] : moves.Carries) {
        solver.CarryParticles(particles, pivot, rotation, translation);
    }
    for (const auto& [particle, position] : moves.Anchors) {
        solver.MoveFixedParticle(particle, position);
    }
}

#pragma endregion
