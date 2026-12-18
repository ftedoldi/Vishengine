#pragma once

#include "Platform/GpuBuffer.h"
#include "Platform/GpuImage.h"
#include "RenderingComponents/RenderContext.h"

#include <entt/entt.hpp>

#include <vulkan/vulkan_core.h>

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
    VkSampler _shadowMapSampler{};

    // Takes the place of the shadow map when there is none.
    GpuImage _noShadowImage;

    // See Lights.glsl.
    GpuBuffer _lightBuffer;
};
