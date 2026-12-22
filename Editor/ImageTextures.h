#pragma once

#include "Platform/Gpu/GpuImage.h"

#include "imgui.h"
#include <ankerl/unordered_dense.h>
#include <vulkan/vulkan_core.h>

#include <cstdint>

class GpuDevice;

// The images of the GPU as ImGui shows them. ImGui::Image wants a texture id: here it is a descriptor set, which the Vulkan backend of ImGui
// makes for an image view. One is kept for each image that is shown, and made again when the image is (a framebuffer that is resized).
class ImageTextures {
public:
    explicit ImageTextures(GpuDevice& device);

    // The texture id of an image, which is moved to the layout that the shaders read it in. The picture is stored from its top row: its
    // uv are {0, 0} to {1, 1}. Valid until the next frame.
    [[nodiscard]] ImTextureID Get(const GpuImage& image);

    // At the start of a frame: frees the descriptor sets of the images that the frame before did not show.
    void RemoveUnused();

    // Frees the descriptor sets, now: before the backend of ImGui is shut down, which owns them.
    void Release();

private:
    struct Entry {
        VkDescriptorSet Set{};
        // Since the last RemoveUnused().
        bool IsUsed{false};
    };

    GpuDevice& _device;

    // By the id of the image: an image made again has another, also at the same address and with the same handles.
    ankerl::unordered_dense::map<uint64_t, Entry> _entries{};
};
