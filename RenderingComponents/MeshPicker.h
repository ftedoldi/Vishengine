#pragma once

#include "Core/Raycaster.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuHostBuffer.h"
#include "Platform/Gpu/GpuImage.h"
#include "RenderingComponents/RenderContext.h"
#include "Resources/MeshPicking.h"

#include <optional>

/**
 * \brief Finds the mesh that is seen in a pixel of a view, also through the transparent parts of the textures.
 */
class MeshPicker {
public:
    /**
     * \brief Makes the picker.
     * \param device The GPU device. It outlives the picker.
     */
    explicit MeshPicker(GpuDevice& device);

    /**
     * \brief Finds the mesh that is seen in a pixel. It waits for the GPU, and leaves other things bound for drawing
     *  than there were.
     * \param context What the rendering systems share. Its scene is up to date: see GpuScene::Update().
     * \param request The view and the pixel to look in.
     * \return Where the mesh was hit, in the world, with its entity and how far it is from the viewpoint. Nothing if
     *  no mesh is there.
     */
    [[nodiscard]] std::optional<RaycastHit> Pick(RenderContext& context, const PickRequest& request) const;

private:
    // The pixel: its identifier, and its depth.
    GpuImage _identifierImage;

    GpuImage _depthImage;

    // Where the two are copied for the CPU, one after the other.
    GpuHostBuffer _readback;
};
