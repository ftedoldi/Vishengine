#pragma once

#include "Core/Raycaster.h"
#include "Platform/Gpu/GpuHostBuffer.h"
#include "Platform/Gpu/GpuImage.h"
#include "RenderingComponents/RenderContext.h"
#include "Resources/MeshPicking.h"

#include <optional>

// Finds the mesh drawn in a pixel of a view, by drawing just that pixel with the identifiers of the instances instead of
// their colors. The result is what is visible, down to the transparent parts of the textures, and it costs little even in
// large scenes: the frustum of a single pixel culls almost everything.
class MeshPicker {
public:
    explicit MeshPicker(GpuDevice& device);

    // The hit refers to the mesh entity. It uses a view of the scene of context, which must be up to date. It waits for the GPU.
    [[nodiscard]] std::optional<RaycastHit> Pick(RenderContext& context, const PickRequest& request) const;

private:
    // The pixel: its identifier, and its depth.
    GpuImage _identifierImage;

    GpuImage _depthImage;

    // Where the two are copied for the CPU, one after the other.
    GpuHostBuffer _readback;
};
