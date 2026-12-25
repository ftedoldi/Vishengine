#pragma once

#include "Physics/Particles/ParticleCollision.h"
#include "Physics/Particles/ParticleRange.h"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief What the CPU knows of the particles of a solver on the GPU, and how to write it as the shaders read it. It
 *  does not use the GPU.
 */
class GpuParticleMirror {
public:
#pragma region Particles

    /**
     * \brief Makes room for a number of particles. The new places hold fixed particles that hold still and do not
     *  collide.
     * \param capacity How many places there are afterwards.
     */
    void Grow(uint32_t capacity);

    /**
     * \brief Puts an object in its places, at rest.
     * \param particles The places of the object.
     * \param positions Where the particles are, in the space of the solver. One for each place.
     * \param inverseMasses 1 / the mass of each particle, in 1/kg, and 0 for a fixed particle. One for each place.
     * \param collision How the particles collide.
     * \param group The particles of a group do not collide with each other. 0 is no group: they collide with
     *  everything.
     */
    void Add(ParticleRange particles, std::span<const glm::vec3> positions, std::span<const float> inverseMasses, ParticleCollision collision, uint32_t group);

    /**
     * \brief Removes an object. Its places hold fixed particles that hold still and do not collide.
     * \param particles The places of the object.
     */
    void Remove(ParticleRange particles);

#pragma endregion

#pragma region Moving

    /**
     * \brief Changes where a particle is, for the CPU. Nothing is sent to the GPU.
     * \param particle The index of the particle.
     * \param position Where the particle is, in the space of the solver.
     */
    void SetPosition(uint32_t particle, glm::vec3 position);

    /**
     * \brief Changes where all the particles are, for the CPU, from what was read back.
     * \param positions One for each place, as the GPU has them: the position in xyz, and a w that is not used.
     */
    void SetPositions(std::span<const glm::vec4> positions);

    /**
     * \brief Changes where all the particles were before the last step, for the CPU, from what was read back.
     * \param positions One for each place, as the GPU has them: the position in xyz, and a w that is not used.
     */
    void SetPreviousPositions(std::span<const glm::vec4> positions);

    /**
     * \brief Moves the positions and the previous ones, e.g. when the origin of the solver changes.
     * \param offset How far they go, in meters.
     */
    void Translate(glm::vec3 offset);

#pragma endregion

#pragma region Packing

    /**
     * \brief Writes the positions of some particles as the shaders read them.
     * \param particles The places of the particles.
     * \return The position in xyz and the inverse mass in w, for each particle.
     */
    [[nodiscard]] std::vector<glm::vec4> PackPositions(ParticleRange particles) const;

    /**
     * \brief Writes the previous positions of some particles as the shaders read them.
     * \param particles The places of the particles.
     * \return The previous position in xyz and the inverse mass in w, for each particle.
     */
    [[nodiscard]] std::vector<glm::vec4> PackPreviousPositions(ParticleRange particles) const;

    /**
     * \brief Writes the velocities of some particles that are at rest as the shaders read them.
     * \param particles The places of the particles.
     * \return A velocity of 0 in xyz and the radius in w, for each particle.
     */
    [[nodiscard]] std::vector<glm::vec4> PackStillVelocities(ParticleRange particles) const;

    /**
     * \brief Writes what the shaders need to find what some particles touch. Where they are now is where they are at
     *  rest in their object.
     * \param particles The places of the particles.
     * \return VE::GpuParticle::ContactDataSize numbers for each particle.
     */
    [[nodiscard]] std::vector<uint32_t> PackContactData(ParticleRange particles) const;

#pragma endregion

#pragma region Getters

    /**
     * \brief Tells how many places for particles there are.
     * \return The number of the places, used and free.
     */
    [[nodiscard]] std::size_t GetCount() const;

    /**
     * \brief Tells where the particles are, as far as the CPU knows.
     * \return The position of each place, in the space of the solver. Valid until there is room for more particles.
     */
    [[nodiscard]] std::span<const glm::vec3> GetPositions() const;

    /**
     * \brief Tells where the particles were before the last step, as far as the CPU knows.
     * \return The position of each place, in the space of the solver. Valid until there is room for more particles.
     */
    [[nodiscard]] std::span<const glm::vec3> GetPreviousPositions() const;

    /**
     * \brief Tells how much the particles move when they are pushed.
     * \return 1 / the mass of each place, in 1/kg, 0 for the fixed particles and the free places. Valid until there is
     *  room for more.
     */
    [[nodiscard]] std::span<const float> GetInverseMasses() const;

    /**
     * \brief Tells how large the particles are.
     * \return The radius of each place, in meters, 0 for the ones that do not collide and the free ones. Valid until
     *  there is room for more.
     */
    [[nodiscard]] std::span<const float> GetRadii() const;

    /**
     * \brief Tells which particles do not collide with each other: the ones of the same group.
     * \return The group of each place, 0 for the ones that collide with everything and the free ones. Valid until
     *  there is room for more.
     */
    [[nodiscard]] std::span<const uint32_t> GetGroups() const;

    /**
     * \brief Tells how far the particles are kept from the others of their object.
     * \return The distance of each place, in meters, 0 for the ones that go through their object and the free ones.
     *  Valid until there is room for more.
     */
    [[nodiscard]] std::span<const float> GetSelfDistances() const;

#pragma endregion

private:
    std::vector<glm::vec3> _positions{};

    std::vector<glm::vec3> _previousPositions{};

    std::vector<float> _inverseMasses{};

    std::vector<float> _radii{};

    std::vector<uint32_t> _groups{};

    std::vector<float> _selfDistances{};
};
