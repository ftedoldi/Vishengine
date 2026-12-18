#pragma once

#include "Platform/GpuImage.h"

#include "imgui.h"
#include <vulkan/vulkan_core.h>

#include <unordered_map>

class GpuDevice;

// The images of the GPU as ImGui shows them. ImGui::Image wants a texture id: here it is a descriptor set, which the Vulkan backend of ImGui
// makes for an image view. One is kept for each image, and made again when the image is (a framebuffer that is resized).
class ImageTextures {
public:
    explicit ImageTextures(GpuDevice& device);

    // The texture id of an image, which is moved to the layout that the shaders read it in. The picture is stored from its top row: its
    // uv are {0, 0} to {1, 1}. Valid until the next frame.
    [[nodiscard]] ImTextureID Get(const GpuImage& image);

    // Frees the descriptor sets, now: before the backend of ImGui is shut down, which owns them.
    void Release();

private:
    struct Entry {
        VkImageView View{};
        VkDescriptorSet Set{};
    };

    GpuDevice& _device;

    // By the address of the image: the view tells when it is another.
    std::unordered_map<const GpuImage*, Entry> _entries{};
};
