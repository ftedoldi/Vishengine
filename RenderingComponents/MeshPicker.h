#pragma once

#include "Core/Raycaster.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuHostBuffer.h"
#include "Platform/Gpu/GpuImage.h"
#include "RenderingComponents/RenderContext.h"
#include "Resources/MeshPicking.h"

#include <optional>

/// @brief Finds the mesh that is seen in a pixel of a view, also through the transparent parts of the textures.
class MeshPicker {
public:
    explicit MeshPicker(GpuDevice& device);

    /// @pre The scene of context is up to date: see GpuScene::Update().
    /// @return Where the mesh was hit, with its entity. None if nothing is there.
    /// @note Waits for the GPU.
    [[nodiscard]] std::optional<RaycastHit> Pick(RenderContext& context, const PickRequest& request) const;

private:
    // The pixel: its identifier, and its depth.
    GpuImage _identifierImage;

    GpuImage _depthImage;

    // Where the two are copied for the CPU, one after the other.
    GpuHostBuffer _readback;
};
