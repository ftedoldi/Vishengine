#pragma once

#include "Platform/GlBuffer.h"
#include "RenderingComponents/RenderContext.h"

#include <entt/entt.hpp>

#include <cstdint>

// Draws the scene with its materials and lights. A class because of its sampler, its texture and the buffer of the lights, on
// the GPU.
// reads: RenderTarget, LitPassTag, ViewTransform, Projection, WorldTransform, PointLight, DirectionalLight, GpuScene (GPU)
// writes: Framebuffer (GPU)
class ScenePassSystem {
public:
    ScenePassSystem();

    ~ScenePassSystem();

    ScenePassSystem(const ScenePassSystem&) = delete;

    ScenePassSystem& operator=(const ScenePassSystem&) = delete;

    ScenePassSystem(ScenePassSystem&&) = delete;

    ScenePassSystem& operator=(ScenePassSystem&&) = delete;

    void Update(const entt::registry& registry, RenderContext& context) const;

private:
    uint32_t _shadowMapSampler{};

    // Takes the place of the shadow map when there is none.
    uint32_t _noShadowTexture{};

    // See Lights.glsl.
    GlBuffer _lightBuffer{GlBuffer::Create()};
};
