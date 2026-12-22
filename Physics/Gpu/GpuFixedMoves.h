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

/// @brief The fixed particles of a GpuParticleSolver that go somewhere during the next step: what they hold is pulled at their velocity.
class GpuFixedMoves {
public:
    /// @param spirvDirectory Where the compiled shaders are.
    GpuFixedMoves(GpuDevice& device, const std::filesystem::path& spirvDirectory);

#pragma region Moves

    /// @brief Once for each particle before a step.
    void Add(uint32_t particle, glm::vec3 start, glm::vec3 target);

    void Translate(glm::vec3 offset);

    [[nodiscard]] uint32_t GetCount() const;

    /// @brief Whether any of these particles is on its way.
    [[nodiscard]] bool ContainsAnyOf(ParticleRange particles) const;

#pragma endregion

#pragma region Steps

    /// @brief Sends them to the GPU.
    void BeginStep();

    void Bind() const;

    /// @brief Puts the particles a part of their way.
    /// @param progress 0 where they were when the step began, 1 where they are when it ends.
    /// @return How many dispatches it made.
    [[nodiscard]] uint32_t Advance(float progress);

    /// @brief Tells the particles where they are now. None is on its way any more.
    void EndStep(GpuParticleBuffers& particles);

#pragma endregion

private:
    // As ParticleAnchors.glsl reads it.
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
