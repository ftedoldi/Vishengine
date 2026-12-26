#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuSampler.h"
#include "Rendering/FogBuffer.h"
#include "Rendering/LightBuffer.h"
#include "Rendering/RenderContext.h"

#include <entt/entt.hpp>

/**
 * \brief Draws the scene with its materials and its lights, where its depths are drawn already, the sky behind it, and the
 *  fog in between.
 */
// reads: View, ViewTransform, Projection, WorldTransform, PointLight, LightCone, DirectionalLight,
//        ShadowCascade, Framebuffer (GPU, the shadow maps), GpuScene (GPU), Sky (GPU),
//        SkySettings (resource), FogSettings (resource)
// writes: SceneTarget (GPU)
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
    void Update(const entt::registry& registry, RenderContext& context);

private:
    // Of the images of the blended surfaces: texel by texel.
    GpuSampler _layerSampler{};

    LightBuffer _lights;

    FogBuffer _fog;
};
