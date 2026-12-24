#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuSampler.h"
#include "RenderingComponents/RenderContext.h"

#include <entt/entt.hpp>

/**
 * \brief Makes the image that is shown from the light of each view, as ImageSettings says, and gives it the depths of the
 *  scene. It runs after the light is drawn, and before what is drawn over the image.
 */
// reads: RenderTarget, ViewTransform, Projection, SceneTarget (GPU), ImageSettings (resource)
// writes: Framebuffer (GPU)
class ToneMappingSystem {
public:
    /**
     * \brief Prepares the system.
     * \param device The GPU device. It outlives the system.
     */
    explicit ToneMappingSystem(GpuDevice& device);

    /**
     * \brief Makes the images. The ones of the targets that cannot be drawn stay as they are.
     * \param registry The registry of the scene.
     * \param context What the rendering systems share.
     */
    void Update(const entt::registry& registry, const RenderContext& context) const;

private:
    // Each texel of the light is read as it is.
    GpuSampler _sampler{};
};
