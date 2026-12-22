#pragma once

#include "Platform/Gpu/GpuDevice.h"

#include <vulkan/vulkan_core.h>

/// @brief The part of ImGui that draws with Vulkan. It lives inside an ImGui context.
namespace ImGuiVulkanBackend {

/// @brief After ImGui::CreateContext().
/// @param colorFormat Of the images that it draws on. It outlives the backend: ImGui keeps a pointer to it.
void Init(const GpuDevice& device, const VkFormat& colorFormat);

/// @brief Before ImGui::DestroyContext().
/// @pre The textures of ImageTextures are released.
void Shutdown();

}
