#pragma once

#include "Components/Physics/Cloth.h"
#include "Components/Physics/LooseParticles.h"
#include "Components/Physics/Rope.h"
#include "Coordinates/Transform.h"
#include "Physics/Constraints/DistanceConstraint.h"
#include "Physics/Particles/ParticleCollision.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <vector>

/**
 * \brief The particles that an object is made of, at rest.
 */
struct ParticleShape {
    /**
     * \brief Where the particles are, in meters, in the space of their entity without its scale.
     */
    std::vector<glm::vec3> Positions{};

    /**
     * \brief The inverse of the mass of each particle, in 1 / kilograms. The ones with 0 are fixed: they follow the
     *  entity.
     */
    std::vector<float> InverseMasses{};

    /**
     * \brief What links the particles, which it names by their place in Positions.
     */
    std::vector<DistanceConstraint> Constraints{};

    ParticleCollision Collision{};
};

/**
 * \brief Makes the particles of the objects from their descriptions. See Docs/Physics.md.
 */
namespace VE::ParticleShapes {

#pragma region From a description

/**
 * \brief Makes the particles of a rope: a line along X, of which the first one is fixed.
 * \param rope The description of the rope.
 * \return The particles. Nothing when the description is not of a rope that can be made.
 */
[[nodiscard]] std::optional<ParticleShape> Make(const Rope& rope);

/**
 * \brief Makes the particles of a cloth: a grid in the XZ plane, row after row from the edge at its entity.
 * \param cloth The description of the cloth.
 * \return The particles. Nothing when the description is not of a cloth that can be made.
 */
[[nodiscard]] std::optional<ParticleShape> Make(const Cloth& cloth);

/**
 * \brief Makes the particles of a block, around its entity.
 * \param particles The description of the block.
 * \return The particles. Nothing when the description is not of a block that can be made.
 */
[[nodiscard]] std::optional<ParticleShape> Make(const LooseParticles& particles);

#pragma endregion

#pragma region For a solver

/**
 * \brief Finds where the particles of an object are in a solver.
 * \param shape The particles of the object.
 * \param world Where its entity is, in the world. Its scale does not count: the sizes of an object are in meters.
 * \param origin Where the origin of the solver is, in the world.
 * \return The place of each particle, in the space of the solver.
 */
[[nodiscard]] std::vector<glm::vec3> PlaceParticles(const ParticleShape& shape, const Transform& world, glm::vec3 origin);

/**
 * \brief Finds what links the particles of an object in a solver.
 * \param shape The particles of the object.
 * \param firstParticle The index of its first particle in the solver.
 * \return The constraints, between the particles of the solver.
 */
[[nodiscard]] std::vector<DistanceConstraint> LinkParticles(const ParticleShape& shape, uint32_t firstParticle);

#pragma endregion

}
