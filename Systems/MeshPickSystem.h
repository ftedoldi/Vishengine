#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "RenderingComponents/MeshPicker.h"
#include "RenderingComponents/RenderContext.h"

#include <entt/entt.hpp>

// Answers the pick request, if there is one. A class because of its mesh picker, on the GPU.
// reads: MeshOwner, GpuScene (GPU)
// writes: MeshPicking (resource)
class MeshPickSystem {
public:
    explicit MeshPickSystem(GpuDevice& device);

    void Update(entt::registry& registry, RenderContext& context) const;

private:
    MeshPicker _meshPicker;
};
