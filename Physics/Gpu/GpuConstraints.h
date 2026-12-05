#pragma once

#include "Physics/Constraints/ColoredConstraints.h"
#include "Physics/Particles/ParticleRange.h"
#include "Platform/GlBuffer.h"
#include "Shaders/Shader.h"

#include <glad/gl.h>

#include <cstdint>
#include <filesystem>
#include <span>

// The distance constraints of a GpuParticleSolver: sorted by color on the GPU, and solved there a color at a time
// (ParticleConstraints.glsl).
class GpuConstraints {
public:
    // shadersDirectory: where its compute shader is.
    explicit GpuConstraints(const std::filesystem::path& shadersDirectory);

#pragma region Constraints

    // inverseMasses: of all the particles. The particles must exist.
    [[nodiscard]] ConstraintRange Add(std::span<const DistanceConstraint> constraints, std::span<const float> inverseMasses);

    void Remove(ConstraintRange constraints);

    // The particles were added or removed: their places take every color again.
    void FreeParticleColors(ParticleRange particles);

#pragma endregion

#pragma region Steps

    // Sends them sorted by color, if any was added or removed.
    void Upload();

    void Bind() const;

    // Uses its shader. Returns how many dispatches it made.
    [[nodiscard]] uint32_t Solve();

#pragma endregion

#pragma region Getters

    // Also of the free places.
    [[nodiscard]] std::span<const DistanceConstraint> Get() const;

    [[nodiscard]] uint32_t GetColorCount() const;

    // All the constraints, in their places, for drawing. Sent now if they changed.
    [[nodiscard]] GLuint GetDrawnBuffer();

#pragma endregion

private:
    Shader _shader;

    ColoredConstraints _constraints{};

    // Sorted by color.
    GlBuffer _sortedBuffer{GlBuffer::Create()};

    // In their places, for drawing.
    GlBuffer _drawnBuffer{};

    bool _isDrawnBufferStale{true};
};
