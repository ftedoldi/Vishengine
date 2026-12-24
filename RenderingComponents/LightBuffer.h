#pragma once

#include "Coordinates/Transform.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuSampler.h"
#include "RenderingComponents/FramebufferStore.h"

#include <entt/entt.hpp>

/**
 * \brief The lights that the shaders draw with, and the shadow maps of the one that casts shadows.
 */
class LightBuffer {
public:
    /**
     * \brief Makes the lights of no scene.
     * \param device The GPU device. It outlives the lights.
     */
    explicit LightBuffer(GpuDevice& device);

    /**
     * \brief Makes the next draws be lit by the lights of a scene, until they are set again.
     * \param registry The registry of the scene.
     * \param framebuffers The framebuffers, with the shadow maps, which are drawn already.
     * \param viewTransform From the world to the view that is drawn.
     */
    void Set(const entt::registry& registry, const FramebufferStore& framebuffers, const Transform& viewTransform);

private:
    GpuDevice& _device;

    GpuSampler _shadowMapSampler{};

    GpuBuffer _buffer;
};
