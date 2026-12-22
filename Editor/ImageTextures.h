#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuImage.h"

#include "imgui.h"
#include <ankerl/unordered_dense.h>
#include <vulkan/vulkan_core.h>

#include <cstdint>

/**
 * \brief The images of the GPU as ImGui::Image() shows them.
 */
class ImageTextures {
public:
    /**
     * \brief Makes it without images.
     * \param device The GPU device. It outlives the textures.
     */
    explicit ImageTextures(GpuDevice& device);

    /**
     * \brief Gives an image to ImGui. Its top left corner has the texture coordinates {0, 0}.
     * \param image The image to show.
     * \return The texture, valid until the next frame.
     */
    [[nodiscard]] ImTextureID Get(const GpuImage& image);

    /**
     * \brief Forgets the images that the last frame did not show. Called at the start of a frame.
     */
    void RemoveUnused();

    /**
     * \brief Forgets every image, before ImGuiVulkanBackend::Shutdown(). It waits for the GPU.
     */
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
