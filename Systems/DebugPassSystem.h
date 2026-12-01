#pragma once

#include "RenderingComponents/LineDrawer.h"
#include "RenderingComponents/RenderContext.h"

#include <entt/entt.hpp>

// Draws the debug lines, and removes the ones that have lasted long enough; and the bounding boxes, colored by whether they are in the
// frustum of the culling viewpoint.
// A class because of its line drawer, on the GPU.
// reads: RenderTarget, ViewTransform, Projection, ViewFrustum, BoundingBox, WorldTransform, FrameTime (resource)
// writes: Framebuffer (GPU), DebugLines (resource)
class DebugPassSystem {
public:
    void Update(entt::registry& registry, const RenderContext& context) const;

private:
    LineDrawer _lineDrawer{};
};
