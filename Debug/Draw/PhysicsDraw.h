#pragma once

#include "Components/Physics/ParticleBody.h"
#include "Coordinates/Transform.h"
#include "Debug/Draw/DebugLines.h"
#include "Debug/Draw/ParticleLines.h"
#include "Resources/PhysicsState.h"

#include <glm/vec3.hpp>

/**
 * @brief The debug lines of the physics, made by PhysicsDebugSystem from PhysicsState. See Docs/Debug.md.
 */
namespace VE::PhysicsDraw {

/**
 * @brief A line along each constraint of a body of the CPU solver, and a cross as large as its sphere on each of its particles
 * that collides.
 * @param lines Where the lines go, for a frame.
 * @param state Where the physics left the particles.
 * @param body Ranges of particles and constraints in state, not IsOnGpu.
 */
void AddBody(DebugLines& lines, const PhysicsState& state, const ParticleBody& body);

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
 * @param state Where the physics left the particles.
 * @return Nothing to draw when the GPU solver has no particles.
 */
[[nodiscard]] ParticleLines MakeParticleLines(const PhysicsState& state);

}
