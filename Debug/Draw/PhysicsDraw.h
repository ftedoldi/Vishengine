#pragma once

#include "Components/Physics/ParticleBody.h"
#include "Coordinates/Transform.h"
#include "Debug/Draw/DebugLines.h"
#include "Debug/Draw/ParticleLines.h"
#include "Physics/Colliders/Solid.h"
#include "Resources/PhysicsEffectsState.h"
#include "Resources/PhysicsState.h"

#include <glm/vec3.hpp>

/**
 * \brief Makes the debug lines of the physics. See Docs/Rendering.md.
 */
namespace VE::PhysicsDraw {

/**
 * \brief Adds a line along each constraint of an object, and a cross as large as it on each particle that collides.
 * \param lines Where the lines go, for a frame.
 * \param state Where the physics left the particles.
 * \param body Which particles and constraints are of the object.
 */
void AddBody(DebugLines& lines, const PhysicsState& state, const ParticleBody& body);

/**
 * \brief Adds a grid on a plane, around where its entity is.
 * \param lines Where the lines go, for a frame.
 * \param world From the entity of the plane to the world. Its Y is the normal.
 */
void AddPlane(DebugLines& lines, const Transform& world);

/**
 * \brief Adds the outline of a solid. The one of a mesh is the box of its triangles.
 * \param lines Where the lines go, for a frame.
 * \param solid The solid, for its shape and its rotation.
 * \param center Where the solid is, in the world.
 */
void AddSolid(DebugLines& lines, const Solid& solid, glm::vec3 center);

/**
 * \brief Makes the lines of all the particles of the effects.
 * \param effects Where the physics effects left the particles.
 * \return The lines. Nothing to draw when there are no such particles.
 */
[[nodiscard]] ParticleLines MakeParticleLines(const PhysicsEffectsState& effects);

}
