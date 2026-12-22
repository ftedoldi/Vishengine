#pragma once

#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuSampler.h"
#include "RenderingComponents/RenderContext.h"

#include <entt/entt.hpp>

// Draws the scene with its materials and lights. A class because of its sampler and the buffer of the lights, on the GPU.
// reads: RenderTarget, LitPassTag, ViewTransform, Projection, WorldTransform, PointLight, DirectionalLight, GpuScene (GPU)
// writes: Framebuffer (GPU)
class ScenePassSystem {
public:
    explicit ScenePassSystem(GpuDevice& device);

    void Update(const entt::registry& registry, RenderContext& context) const;

private:
    GpuSampler _shadowMapSampler{};

    // See Lights.glsl.
    GpuBuffer _lightBuffer;
};
