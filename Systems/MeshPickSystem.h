#pragma once

#include "RenderingComponents/MeshPicker.h"
#include "RenderingComponents/RenderContext.h"

#include <entt/entt.hpp>

// Answers the pick requests. A class because of its mesh picker, on the GPU.
// reads: PickRequest, MeshOwner, GpuScene (GPU)
// writes: PickResult
class MeshPickSystem {
public:
    void Update(entt::registry& registry, RenderContext& context) const;

private:
    MeshPicker _meshPicker{};
};
