#pragma once

#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuSampler.h"
#include "RenderingComponents/RenderContext.h"

#include <entt/entt.hpp>

/**
 * \brief Draws the scene with its materials and its lights.
 */
// reads: RenderTarget, LitPassTag, ViewTransform, Projection, WorldTransform, PointLight, LightCone, DirectionalLight,
//        ShadowCascade, GpuScene (GPU)
// writes: Framebuffer (GPU)
class ScenePassSystem {
public:
    /**
     * \brief Makes the system.
     * \param device The GPU device. It outlives the system.
     */
    explicit ScenePassSystem(GpuDevice& device);

    /**
     * \brief Draws the scene in the views that show it. The shadow maps of the frame are drawn already.
     * \param registry The registry of the scene.
     * \param context What the rendering systems share. Its scene is up to date.
     */
    void Update(const entt::registry& registry, RenderContext& context) const;

private:
    GpuSampler _shadowMapSampler{};

    // Of the images of the blended surfaces: texel by texel.
    GpuSampler _layerSampler{};

    // See Lights.glsl.
    GpuBuffer _lightBuffer;
};
