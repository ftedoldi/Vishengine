#pragma once

#include "Coordinates/Transform.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "Debug/Draw/ParticleLines.h"

#include <glm/glm.hpp>

/**
 * \brief Draws the debug lines of the particles that are simulated on the GPU into the framebuffer that is bound.
 */
class ParticleLineDrawer {
public:
    /**
     * \brief Makes the drawer.
     * \param device The GPU device. It outlives the drawer.
     * \param pipeline The pipeline to draw with: RenderShaders::ParticleLines. It outlives the drawer.
     */
    ParticleLineDrawer(GpuDevice& device, const GpuPipeline& pipeline);

    /**
     * \brief Draws the lines, seen from a viewpoint. Their buffers stay bound at the first numbers of Bindings.h.
     * \param lines The lines to draw. Nothing happens when there are none.
     * \param viewTransform From the world to the view.
     * \param projectionMatrix From the view to clip space.
     */
    void Draw(const ParticleLines& lines, const Transform& viewTransform, const glm::mat4& projectionMatrix) const;

private:
    GpuDevice& _device;

    const GpuPipeline& _pipeline;
};
