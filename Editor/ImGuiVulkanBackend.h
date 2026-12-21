#pragma once

#include <vulkan/vulkan_core.h>

class GpuDevice;

// The Vulkan backend of ImGui, which draws its draw data with commands that it records. It lives in an ImGui context that exists: Init() after
// ImGui::CreateContext(), Shutdown() before ImGui::DestroyContext().
namespace ImGuiVulkanBackend {

// It draws inside a rendering scope that GpuCommands begins (BeginRenderingForOthers), on images of colorFormat. ImGui keeps a pointer to
// colorFormat: it must outlive the backend.
void Init(const GpuDevice& device, const VkFormat& colorFormat);

// The textures that were made with ImGui_ImplVulkan_AddTexture are freed first.
void Shutdown();

}
