#pragma once

#include "AssetStores/AssetLibrary.h"
#include "Core/Raycaster.h"
#include "RenderingComponents/GpuScene.h"
#include "Resources/MeshPicking.h"
#include "Shaders/Shader.h"

#include <cstddef>
#include <cstdint>
#include <optional>

// Finds the mesh drawn in a pixel of a view, by drawing just that pixel with the identifiers of the instances instead of
// their colors. The result is what is visible, down to the transparent parts of the textures, and it costs little even in
// large scenes: the frustum of a single pixel culls almost everything.
class MeshPicker {
public:
    MeshPicker();

    ~MeshPicker();

    MeshPicker(const MeshPicker&) = delete;

    MeshPicker& operator=(const MeshPicker&) = delete;

    MeshPicker(MeshPicker&&) = delete;

    MeshPicker& operator=(MeshPicker&&) = delete;

    // The hit refers to the mesh entity. It uses a view of gpuScene, which must be up to date. It waits for the GPU.
    [[nodiscard]] std::optional<RaycastHit> Pick(GpuScene& gpuScene,
                                                 std::size_t view,
                                                 const AssetLibrary& assets,
                                                 const Shader& cullingShader,
                                                 const Shader& pickingShader,
                                                 const PickRequest& request) const;

private:
    uint32_t _framebuffer{};

    uint32_t _identifierTexture{};

    uint32_t _depthTexture{};
};
