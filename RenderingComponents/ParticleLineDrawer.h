#pragma once

#include "Coordinates/Transform.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "Resources/ParticleLines.h"

#include <glm/glm.hpp>

/// @brief Draws the debug lines of the particles that are in buffers of the GPU into the framebuffer that is bound. See ParticleLines.
class ParticleLineDrawer {
public:
    /// @param pipeline RenderShaders::ParticleLines. It outlives the drawer.
    ParticleLineDrawer(GpuDevice& device, const GpuPipeline& pipeline);

    /// @brief Draws them as seen with the given view and projection. It leaves its buffers bound at the first numbers of Bindings.h.
    void Draw(const ParticleLines& lines, const Transform& viewTransform, const glm::mat4& projectionMatrix) const;

private:
    GpuDevice& _device;

    const GpuPipeline& _pipeline;
};
