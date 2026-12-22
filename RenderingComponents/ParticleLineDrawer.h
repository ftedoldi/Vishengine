#pragma once

#include "Coordinates/Transform.h"
#include "Platform/Gpu/GpuPipeline.h"

#include <glm/glm.hpp>

#include <cstdint>

class GpuDevice;
struct ParticleLines;

// Draws the debug lines of the particles that are in buffers of the GPU (see ParticleLines) into the render target that is set: their ends
// are found there by a vertex shader, from the number of each vertex, so that nothing comes back to the CPU.
class ParticleLineDrawer {
public:
    explicit ParticleLineDrawer(GpuDevice& device);

    // As seen with the given view and projection. It binds the buffers of the lines where its shader reads them: who had others
    // there binds them again.
    void Draw(const ParticleLines& lines, const Transform& viewTransform, const glm::mat4& projectionMatrix) const;

private:
    GpuDevice& _device;

    // Without vertex buffers: the shader finds the ends from the number of the vertex.
    GpuPipeline _pipeline;
};
