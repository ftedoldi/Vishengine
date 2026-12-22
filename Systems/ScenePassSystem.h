#pragma once

#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuSampler.h"
#include "RenderingComponents/RenderContext.h"

#include <entt/entt.hpp>

class GpuDevice;

// Draws the scene with its materials and lights. A class because of its sampler, its texture and the buffer of the lights, on
// the GPU.
// reads: RenderTarget, LitPassTag, ViewTransform, Projection, WorldTransform, PointLight, DirectionalLight, GpuScene (GPU)
// writes: Framebuffer (GPU)
class ScenePassSystem {
public:
    explicit ScenePassSystem(GpuDevice& device);

    ScenePassSystem(const ScenePassSystem&) = delete;

    ScenePassSystem& operator=(const ScenePassSystem&) = delete;

    ScenePassSystem(ScenePassSystem&&) = delete;

    ScenePassSystem& operator=(ScenePassSystem&&) = delete;

    void Update(const entt::registry& registry, RenderContext& context) const;

private:
    GpuSampler _shadowMapSampler{};

    // Takes the place of the shadow map when there is none.
    GpuImage _noShadowImage;

    // See Lights.glsl.
    GpuBuffer _lightBuffer;
};
