#pragma once

#include "Core/Physics/SolverUtils.h"
#include "DataStructures/Plane.h"
#include "Physics/Particles/ParticleArrays.h"
#include "Physics/Particles/ParticleCollision.h"
#include "Physics/Particles/ParticleRange.h"
#include "Physics/Particles/ParticleSolver.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief Objects made of particles for the tests of the solvers, and what is measured of them.
 */
namespace ParticleTesting {

/**
 * \brief The radius of the spheres of AddBlock(), in meters.
 */
constexpr float BlockRadius{0.1f};

/**
 * \brief The mass of each sphere of AddBlock(), in kilograms.
 */
constexpr float BlockMass{0.05f};

/**
 * \brief Particles before they are in a solver.
 */
struct PlacedParticles {
    std::vector<glm::vec3> Positions{};

    /**
     * \brief 1 / the mass of each particle, in 1/kg, 0 for the fixed ones.
     */
    std::vector<float> InverseMasses{};
};

/**
 * \brief A particle before it is in the arrays of a solver, at rest and without a group unless it says otherwise.
 */
struct LoneParticle {
    glm::vec3 Position{};

    glm::vec3 Velocity{0.f};

    float InverseMass{1.f};

    float Radius{BlockRadius};

    uint32_t Group{0};
};

#pragma region Objects

/**
 * \brief Makes the arrays of a solver without one, for the tests of its parts.
 * \param particles The particles, in the order of their places.
 * \return The arrays, with no other place.
 */
[[nodiscard]] ParticleArrays MakeArrays(const std::vector<LoneParticle>& particles);

/**
 * \brief Places the particles of AddBlock().
 * \param center The center of the block.
 * \param counts How many spheres there are along each axis.
 * \param spacing How far apart the centers of two spheres side by side are, in meters.
 * \return The spheres.
 */
[[nodiscard]] PlacedParticles PlaceBlock(glm::vec3 center, glm::uvec3 counts, float spacing);

/**
 * \brief Places the particles of AddTwoLayers().
 * \param lowerHeight The height of the lower layer, in meters.
 * \param upperHeight The height of the upper layer, in meters.
 * \param side How many particles there are along a side of a layer.
 * \return The particles.
 */
[[nodiscard]] PlacedParticles PlaceTwoLayers(float lowerHeight, float upperHeight, uint32_t side);

/**
 * \brief Places the particles of AddUnevenBlock().
 * \param counts How many spheres there are along each axis.
 * \return The spheres, the same ones at every call.
 */
[[nodiscard]] PlacedParticles PlaceUnevenBlock(glm::uvec3 counts);

/**
 * \brief Adds a block of spheres that collide with everything.
 * \tparam Solver The solver.
 * \param solver Where the spheres are added.
 * \param center The center of the block.
 * \param counts How many spheres there are along each axis.
 * \param spacing How far apart the centers of two spheres side by side are, in meters.
 * \return Their places: sphere (x, y, z) is the one at x * counts.y * counts.z + y * counts.z + z.
 */
template<SolvesParticles Solver>
[[nodiscard]] ParticleRange AddBlock(Solver& solver, glm::vec3 center, glm::uvec3 counts, float spacing = 0.22f);

/**
 * \brief Adds two square layers of particles, 10 cm apart in each: a single object, as a cloth folded in two without its
 *  threads.
 * \tparam Solver The solver.
 * \param solver Where the particles are added.
 * \param lowerHeight The height of the lower layer, in meters. Its particles are fixed.
 * \param upperHeight The height of the upper layer, in meters.
 * \param side How many particles there are along a side of a layer.
 * \param collision How the particles collide.
 * \return Their places: the upper layer is the second half.
 */
template<SolvesParticles Solver>
[[nodiscard]] ParticleRange AddTwoLayers(Solver& solver, float lowerHeight, float upperHeight, uint32_t side, ParticleCollision collision);

/**
 * \brief Adds a block of spheres of 10 cm that collide with everything, a little out of order so that they do not stay in
 *  columns. The lowest ones are a little over the height 0.
 * \tparam Solver The solver.
 * \param solver Where the spheres are added.
 * \param counts How many spheres there are along each axis.
 * \return Their places, in the order of AddBlock().
 */
template<SolvesParticles Solver>
[[nodiscard]] ParticleRange AddUnevenBlock(Solver& solver, glm::uvec3 counts);

/**
 * \brief Adds a flat square cloth, 10 cm from a particle to the next: they are linked along the sides, along the two
 *  diagonals of each square, and each with the second next one along the sides.
 * \param solver Where the cloth is added.
 * \param side How many particles there are along a side. The ones of the first row are fixed.
 * \param corner Where the first particle is. The cloth goes from there towards +X and +Z.
 * \param collision How the particles collide.
 * \return Their places, row after row.
 */
ParticleRange AddClothGrid(ParticleSolver& solver, uint32_t side, glm::vec3 corner = glm::vec3{0.f}, ParticleCollision collision = {});

/**
 * \brief Makes a plane through the origin that goes down towards +X.
 * \param degrees How steep the plane is, in degrees.
 * \return The plane.
 */
[[nodiscard]] Plane Slope(float degrees);

#pragma endregion

#pragma region Measures

/**
 * \brief Finds the largest speed of some particles.
 * \param velocities The velocity of each place of the solver.
 * \param range The places of the particles.
 * \return The speed, in meters per second.
 */
[[nodiscard]] float FastestSpeed(std::span<const glm::vec3> velocities, ParticleRange range);

/**
 * \brief Finds how fast the particle that goes up the fastest goes.
 * \param velocities The velocity of each place of the solver.
 * \param range The places of the particles.
 * \return The speed along +Y, in meters per second, 0 when none goes up.
 */
[[nodiscard]] float FastestUp(std::span<const glm::vec3> velocities, ParticleRange range);

/**
 * \brief Finds how far apart the two particles that are the closest are.
 * \param positions The position of each place of the solver.
 * \param range The places of the particles.
 * \return The distance between their centers, in meters.
 */
[[nodiscard]] float ClosestTwo(std::span<const glm::vec3> positions, ParticleRange range);

#pragma endregion

template<SolvesParticles Solver>
ParticleRange AddBlock(Solver& solver, const glm::vec3 center, const glm::uvec3 counts, const float spacing) {
    const auto placed{PlaceBlock(center, counts, spacing)};
    return solver.AddParticles(placed.Positions, placed.InverseMasses, {.Radius = BlockRadius, .WithEachOther = true});
}

template<SolvesParticles Solver>
ParticleRange AddTwoLayers(Solver& solver, const float lowerHeight, const float upperHeight, const uint32_t side, const ParticleCollision collision) {
    const auto placed{PlaceTwoLayers(lowerHeight, upperHeight, side)};
    return solver.AddParticles(placed.Positions, placed.InverseMasses, collision);
}

template<SolvesParticles Solver>
ParticleRange AddUnevenBlock(Solver& solver, const glm::uvec3 counts) {
    const auto placed{PlaceUnevenBlock(counts)};
    return solver.AddParticles(placed.Positions, placed.InverseMasses, {.Radius = 0.1f, .WithEachOther = true});
}

}
