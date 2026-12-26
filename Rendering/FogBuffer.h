#pragma once

#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"

#include <entt/entt.hpp>

/**
 * \brief The fog of a scene on the GPU, for the shaders that draw it.
 */
class FogBuffer {
public:
    /**
     * \brief Makes the buffer.
     * \param device The GPU device. It outlives the buffer.
     */
    explicit FogBuffer(GpuDevice& device);

    /**
     * \brief Makes the next draws have the fog of a scene.
     * \param registry The registry of the scene, with a FogSettings or without fog.
     */
    void Set(const entt::registry& registry);

private:
    GpuDevice& _device;

    GpuBuffer _buffer;
};
