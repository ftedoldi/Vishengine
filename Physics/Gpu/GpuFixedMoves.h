#pragma once

#include "Physics/Gpu/GpuParticleBuffers.h"
#include "Physics/Particles/ParticleRange.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuPipeline.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <filesystem>
#include <vector>

/**
 * \brief The fixed particles of a solver on the GPU that go somewhere during the next step: what they hold is pulled
 *  at their velocity.
 */
class GpuFixedMoves {
public:
    /**
     * \brief Makes it without particles to move.
     * \param device The GPU device. It outlives the moves.
     * \param spirvDirectory The directory of the compiled shaders.
     */
    GpuFixedMoves(GpuDevice& device, const std::filesystem::path& spirvDirectory);

#pragma region Moves

    /**
     * \brief Sends a fixed particle somewhere. It gets there during the next step. At most once for each particle
     *  before a step.
     * \param particle The index of the fixed particle.
     * \param start Where the particle is, in the space of the solver.
     * \param target Where the particle goes, in the space of the solver.
     */
    void Add(uint32_t particle, glm::vec3 start, glm::vec3 target);

    /**
     * \brief Forgets where some particles go, as when they are removed.
     * \param particles The particles, whether they go somewhere or not.
     */
    void Remove(ParticleRange particles);

    /**
     * \brief Forgets where all the particles go, as when a step moves nothing: they stay where they are.
     */
    void Clear();

    /**
     * \brief Moves where the particles come from and where they go, e.g. when the origin of the solver changes.
     * \param offset How far, in meters.
     */
    void Translate(glm::vec3 offset);

    /**
     * \brief Tells how many particles go somewhere during the step.
     * \return The number of the particles.
     */
    [[nodiscard]] uint32_t GetCount() const;

    /**
     * \brief Tells whether any of some particles goes somewhere during the step.
     * \param particles The particles to look for.
     * \return Whether there is one.
     */
    [[nodiscard]] bool ContainsAnyOf(ParticleRange particles) const;

#pragma endregion

#pragma region Steps

    /**
     * \brief Begins a step: sends to the GPU where the particles go.
     */
    void BeginStep();

    /**
     * \brief Lets the shaders find where the particles go.
     */
    void Bind() const;

    /**
     * \brief Puts the particles a part of their way. The moves and the particles are bound.
     * \param progress The part of the step that is done: 0 at its start, 1 at its end.
     * \return How many dispatches it made.
     */
    [[nodiscard]] uint32_t Advance(float progress);

    /**
     * \brief Ends the step: the particles are where they were sent, and none goes anywhere any more.
     * \param particles The particles of the solver, which are told where the moved ones are now.
     */
    void EndStep(GpuParticleBuffers& particles);

#pragma endregion

private:
    // As ParticleFixedMoves.glsl reads it.
    struct Move {
        glm::vec3 Start{};
        uint32_t Particle{};
        glm::vec3 Target{};
        float Padding{};
    };

    GpuDevice& _device;

    GpuPipeline _pipeline;

    std::vector<Move> _moves{};

    GpuBuffer _buffer;
};
