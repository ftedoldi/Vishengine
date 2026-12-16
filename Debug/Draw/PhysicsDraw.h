#pragma once

#include "Components/Physics/ParticleBody.h"
#include "Coordinates/Transform.h"
#include "Debug/Draw/DebugLines.h"
#include "Debug/Draw/ParticleLines.h"
#include "Physics/Colliders/Solid.h"
#include "Physics/Constraints/DistanceConstraint.h"

#include <glm/vec3.hpp>

#include <span>

class GpuParticleSolver;

/**
 * @brief The particles of a solver as they are drawn: Alpha of the way from where they were to where they are, around Origin.
 */
struct ParticlesToDraw {
    std::span<const glm::vec3> Positions{};
    std::span<const glm::vec3> PreviousPositions{};
    std::span<const float> Radii{};
    std::span<const DistanceConstraint> Constraints{};
    float Alpha{1.f};
    glm::vec3 Origin{0.f};
};

/**
 * @brief The debug lines of the physics, made by PhysicsSystem when DebugShowFlags::PhysicsLines is on. See Docs/Debug.md.
 */
namespace VE::PhysicsDraw {

/**
 * @brief A line along each constraint of a body, and a cross as large as its sphere on each of its particles that collides.
 * @param lines Where the lines go, for a frame.
 * @param particles The particles of the solver of body.
 * @param body Ranges of particles and constraints in particles.
 */
void AddBody(DebugLines& lines, const ParticlesToDraw& particles, const ParticleBody& body);

/**
 * @brief A grid on a plane, around where its entity is.
 * @param lines Where the lines go, for a frame.
 * @param world World transform of the entity of the plane, whose Y is the normal.
 */
void AddPlane(DebugLines& lines, const Transform& world);

/**
 * @brief The outline of a solid: circles around a sphere, the edges of a box, a capsule, the box of the triangles of a mesh.
 * @param lines Where the lines go, for a frame.
 * @param solid The solid, of which only its shape and its rotation are read.
 * @param center Where it is, in the world.
 */
void AddSolid(DebugLines& lines, const Solid& solid, glm::vec3 center);

/**
 * @brief The lines of all the particles of the GPU solver, which DebugPassSystem draws from its buffers.
 * @param solver The solver, whose constraints are sent to the GPU now if they changed.
 * @param alpha How far from where they were to where they are the particles are drawn.
 * @param origin Where the origin of the solver is, in the world.
 * @return Nothing to draw when the solver has no particles.
 */
[[nodiscard]] ParticleLines MakeParticleLines(GpuParticleSolver& solver, float alpha, glm::vec3 origin);

}
