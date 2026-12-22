#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuImage.h"

#include "imgui.h"
#include <ankerl/unordered_dense.h>
#include <vulkan/vulkan_core.h>

#include <cstdint>

/// @brief The images of the GPU as ImGui::Image() shows them.
class ImageTextures {
public:
    explicit ImageTextures(GpuDevice& device);

    /// @brief The texture id of an image, whose top left corner has the texture coordinates {0, 0}.
    /// @return Valid until the next frame.
    [[nodiscard]] ImTextureID Get(const GpuImage& image);

    /// @brief At the start of a frame: forgets the images that the frame before did not show.
    void RemoveUnused();

    /// @brief Forgets every image, before ImGuiVulkanBackend::Shutdown().
    void Release();

private:
    // What the backend of ImGui draws an image with.
    struct Entry {
        VkDescriptorSet Set{};
        // Since the last RemoveUnused().
        bool IsUsed{false};
    };

    GpuDevice& _device;

    // By the id of the image, which changes when the image is made again.
    ankerl::unordered_dense::map<uint64_t, Entry> _entries{};
};
