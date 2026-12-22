#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "RenderingComponents/LineDrawer.h"
#include "RenderingComponents/ParticleLineDrawer.h"
#include "RenderingComponents/RenderContext.h"
#include "RenderingComponents/RenderShaders.h"

#include <entt/entt.hpp>

/**
 * \brief Draws over the views that ask for it what helps to debug: the debug lines, the particles, and the bounding
 *  boxes, red when the frustum of the culling viewpoint touches them, otherwise green.
 */
// reads: RenderTarget, ViewTransform, Projection, BoundingBox, WorldTransform, FrameTime (resource), ParticleLines (resource)
// writes: Framebuffer (GPU), DebugLines (resource)
class DebugPassSystem {
public:
    /**
     * \brief Makes the system.
     * \param device The GPU device. It outlives the system.
     * \param shaders The pipelines to draw with. They outlive the system.
     */
    DebugPassSystem(GpuDevice& device, const RenderShaders& shaders);

    /**
     * \brief Draws over the views that are drawn already, then removes the debug lines that have lasted long enough.
     * \param registry The registry of the scene.
     * \param context What the rendering systems share.
     */
    void Update(entt::registry& registry, const RenderContext& context) const;

private:
    LineDrawer _lineDrawer;

    ParticleLineDrawer _particleLineDrawer;
};
