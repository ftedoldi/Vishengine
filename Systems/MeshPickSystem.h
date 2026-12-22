#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "RenderingComponents/MeshPicker.h"
#include "RenderingComponents/RenderContext.h"

#include <entt/entt.hpp>

/**
 * \brief Answers the request to find the mesh in a pixel, if there is one.
 */
// reads: MeshOwner, GpuScene (GPU)
// writes: MeshPicking (resource)
class MeshPickSystem {
public:
    /**
     * \brief Makes the system.
     * \param device The GPU device. It outlives the system.
     */
    explicit MeshPickSystem(GpuDevice& device);

    /**
     * \brief Puts the result in the place of the request. It waits for the GPU, but only when there is a request.
     * \param registry The registry of the scene.
     * \param context What the rendering systems share. Its scene is up to date.
     */
    void Update(entt::registry& registry, RenderContext& context) const;

private:
    MeshPicker _meshPicker;
};
