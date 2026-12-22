#pragma once

#include "Components/RenderingComponents.h"
#include "Coordinates/Transform.h"
#include "Debug/Rendering/CullingOverlay.h"
#include "Debug/Rendering/LineDrawer.h"
#include "Debug/Rendering/ParticleLineDrawer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "RenderingComponents/RenderContext.h"
#include "RenderingComponents/RenderShaders.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>

/**
 * \brief Draws over the views that ask for it what helps to debug: the debug lines, the particles, and the meshes
 *  colored by whether the frustum that is shown keeps them.
 */
// reads: RenderTarget, DebugView, ViewTransform, Projection, GpuScene (GPU), FrameTime (resource), ParticleLines (resource)
// writes: Framebuffer (GPU), DebugLines (resource), CullingCounts (resource)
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
     *  With a view of the culling it waits for the GPU, to count what is kept.
     * \param registry The registry of the scene.
     * \param context What the rendering systems share.
     */
    void Update(entt::registry& registry, RenderContext& context);

private:
    // The meshes of a target, over its image, in the colors of VE::Culling.
    void _drawCullingOverlay(entt::registry& registry, RenderContext& context, entt::entity targetEntity, const RenderTarget& target,
                             const Transform& viewTransform, const glm::mat4& projectionMatrix);

    LineDrawer _lineDrawer;

    ParticleLineDrawer _particleLineDrawer;

    CullingOverlay _cullingOverlay;
};
