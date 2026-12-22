#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "RenderingComponents/LineDrawer.h"
#include "RenderingComponents/ParticleLineDrawer.h"
#include "RenderingComponents/RenderContext.h"
#include "RenderingComponents/RenderShaders.h"

#include <entt/entt.hpp>

// Draws the debug lines, and removes the ones that have lasted long enough; the lines of the particles that are on the GPU, from
// there; and the bounding boxes, colored by whether they are in the frustum of the culling viewpoint.
// A class because of its line drawers, on the GPU.
// reads: RenderTarget, ViewTransform, Projection, BoundingBox, WorldTransform, FrameTime (resource), ParticleLines (resource)
// writes: Framebuffer (GPU), DebugLines (resource)
class DebugPassSystem {
public:
    // shaders: they outlive the system.
    DebugPassSystem(GpuDevice& device, const RenderShaders& shaders);

    void Update(entt::registry& registry, const RenderContext& context) const;

private:
    LineDrawer _lineDrawer;

    ParticleLineDrawer _particleLineDrawer;
};
