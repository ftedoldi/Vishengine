#pragma once

#include "Components/RenderingComponents.h"
#include "Coordinates/Transform.h"
#include "Debug/Rendering/CullingOverlay.h"
#include "Debug/Rendering/LineDrawer.h"
#include "Debug/Rendering/ParticleLineDrawer.h"
#include "RenderingComponents/RenderContext.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>

// Draws the debug lines, and removes the ones that have lasted long enough; the lines of the particles that are on the GPU, from
// there; and the meshes, colored by whether the frustum of the shown culling viewpoint keeps them, with how many it keeps.
// A class because of its line drawers and its overlay, on the GPU.
// reads: RenderTarget, DebugView, ViewTransform, Projection, GpuScene (GPU), FrameTime (resource), ParticleLines (resource)
// writes: Framebuffer (GPU), DebugLines (resource), CullingCounts (resource)
class DebugPassSystem {
public:
    void Update(entt::registry& registry, RenderContext& context);

private:
    // The meshes of a target, over its image, in the colors of VE::Culling.
    void _drawCullingOverlay(entt::registry& registry, RenderContext& context, entt::entity targetEntity, const RenderTarget& target,
                             const Transform& viewTransform, const glm::mat4& projectionMatrix);

    LineDrawer _lineDrawer{};

    ParticleLineDrawer _particleLineDrawer{};

    CullingOverlay _cullingOverlay{};
};
