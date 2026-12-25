#pragma once

#include "Physics/Gpu/GpuParticleMirror.h"
#include "Physics/Particles/ParticleCollision.h"
#include "Physics/Particles/ParticleRange.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief The particles of a solver on the GPU, an element of each buffer for each place, and what the CPU knows of
 *  them.
 */
class GpuParticleBuffers {
public:
    /**
     * \brief Makes it without particles.
     * \param device The GPU device. It outlives the buffers.
     */
    explicit GpuParticleBuffers(GpuDevice& device);

#pragma region Particles

    /**
     * \brief Makes room for a number of particles. The new places hold fixed particles that hold still and do not
     *  collide.
     * \param capacity How many places there are afterwards, not less than now.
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

    /**
     * \brief Lets the shaders find the positions, the velocities, the corrections and the contact data of the particles.
     */
    void Bind() const;

#pragma endregion

#pragma region Moving

    /**
     * \brief Changes the velocity of a particle. It does nothing to a fixed one.
     * \param particle The index of the particle.
     * \param velocity The new velocity, in meters per second.
     */
    void SetVelocity(uint32_t particle, glm::vec3 velocity);

    /**
     * \brief Takes note of where a fixed particle is, after a shader moved it: it is then known without waiting for
     *  the GPU.
     * \param particle The index of the fixed particle.
     * \param position Where the particle is, in the space of the solver.
     */
    void SetFixedPosition(uint32_t particle, glm::vec3 position);

    /**
     * \brief Makes the positions of now the previous ones. It comes before a step.
     */
    void KeepPreviousPositions();

    /**
     * \brief Takes note that a shader moved the particles: the positions are read back when they are next asked for.
     */
    void MarkMoved();

    /**
     * \brief Makes the positions that the contacts wrote the ones of the particles, and lets the shaders find them.
     */
    void SwapPositions();

    /**
     * \brief Moves all the particles, e.g. when the origin of the solver changes. It waits for the GPU.
     * \param offset How far they go, in meters.
     */
    void Translate(glm::vec3 offset);

#pragma endregion

#pragma region Reading back

    /**
     * \brief Reads where the particles are. It waits for the GPU if they moved since the last read.
     * \return The position of each place, in the space of the solver. Valid until there is room for more particles.
     */
    [[nodiscard]] std::span<const glm::vec3> ReadPositions();

    /**
     * \brief Reads where the particles were before the last step. It waits for the GPU if there was a step since the
     *  last read.
     * \return The position of each place, in the space of the solver. Valid until there is room for more particles.
     */
    [[nodiscard]] std::span<const glm::vec3> ReadPreviousPositions();

    /**
     * \brief Reads how the particles move. It waits for the GPU.
     * \return The velocity of each place, in meters per second.
     */
    [[nodiscard]] std::vector<glm::vec3> ReadVelocities() const;

    /**
     * \brief Reads what the shaders keep of the particles to find what they touch. It waits for the GPU.
     * \return VE::GpuParticle::ContactDataSize numbers for each place.
     */
    [[nodiscard]] std::vector<uint32_t> ReadContactData() const;

    /**
     * \brief Tells how many times the positions were read back.
     * \return The number of the reads, of the previous positions too.
     */
    [[nodiscard]] uint32_t GetReadCount() const;

#pragma endregion

#pragma region Getters

    /**
     * \brief Tells how many places for particles there are.
     * \return The number of the places, used and free.
     */
    [[nodiscard]] std::size_t GetCount() const;

    /**
     * \brief Gives what is known of the particles without waiting for the GPU.
     * \return What the CPU knows. The positions are exact for the fixed particles, and as of the last read for the
     *  others.
     */
    [[nodiscard]] const GpuParticleMirror& GetMirror() const;

    /**
     * \brief Gives the buffer of the positions. After SwapPositions() it is another one.
     * \return The position in xyz, in the space of the solver, and the inverse mass in w, for each place.
     */
    [[nodiscard]] const GpuBuffer& GetPositionBuffer() const;

    /**
     * \brief Gives the buffer of the positions before the last step.
     * \return The position in xyz, in the space of the solver, and the inverse mass in w, for each place.
     */
    [[nodiscard]] const GpuBuffer& GetPreviousPositionBuffer() const;

    /**
     * \brief Gives the buffer of the velocities.
     * \return The velocity in xyz, in meters per second, and the radius in w, in meters, for each place.
     */
    [[nodiscard]] const GpuBuffer& GetVelocityBuffer() const;

    /**
     * \brief Gives the buffer that the contacts write the positions to.
     * \return A buffer like the one of the positions, whose contents are undefined until they are written.
     */
    [[nodiscard]] const GpuBuffer& GetNextPositionBuffer() const;

#pragma endregion

private:
    // Sends the particles of a range, at rest where the mirror has them.
    void _upload(ParticleRange particles);

    GpuDevice& _device;

    GpuParticleMirror _mirror{};

    GpuBuffer _positionBuffer;

    GpuBuffer _previousPositionBuffer;

    GpuBuffer _velocityBuffer;

    GpuBuffer _correctionBuffer;

    GpuBuffer _nextPositionBuffer;

    GpuBuffer _contactDataBuffer;

    // The ones of the mirror are not the ones of the GPU any more.
    bool _arePositionsStale{false};

    bool _arePreviousPositionsStale{false};

    uint32_t _readCount{0};
};
