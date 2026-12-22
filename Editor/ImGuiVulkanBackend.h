#pragma once

#include "Platform/Gpu/GpuDevice.h"

#include <vulkan/vulkan_core.h>

/**
 * \brief The part of ImGui that draws with Vulkan. It lives inside an ImGui context.
 */
namespace ImGuiVulkanBackend {

/**
 * \brief Starts the backend, after ImGui::CreateContext().
 * \param device The GPU device. It outlives the backend.
 * \param colorFormat The format of the images that it draws on. It outlives the backend.
 */
void Init(const GpuDevice& device, const VkFormat& colorFormat);

/**
 * \brief Stops the backend, after ImageTextures::Release() and before ImGui::DestroyContext().
 */
void Shutdown();

}
