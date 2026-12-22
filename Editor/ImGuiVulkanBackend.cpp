#include "ImGuiVulkanBackend.h"

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/VulkanCheck.h"

#include "backends/imgui_impl_vulkan.h"

namespace {

// The descriptors that the backend can hand out for images: one for each texture of the editor, and the font.
constexpr uint32_t DescriptorCount{64};

// The frames of the backend that can be drawn at once.
constexpr uint32_t BackendFrames{3};

void CheckBackend(const VkResult result) {
    VE::Vulkan::Check(result, "ImGui Vulkan backend");
}

}

void ImGuiVulkanBackend::Init(const GpuDevice& device, const VkFormat& colorFormat) {
    // No render pass, only the format of what it draws on.
    const VkPipelineRenderingCreateInfo rendering{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .colorAttachmentCount = 1,
        .pColorAttachmentFormats = &colorFormat,
    };
    ImGui_ImplVulkan_InitInfo info{};
    info.ApiVersion = VK_API_VERSION_1_3;
    info.Instance = device.GetInstance();
    info.PhysicalDevice = device.GetPhysicalDevice();
    info.Device = device.GetDevice();
    info.QueueFamily = device.GetQueueFamily();
    info.Queue = device.GetQueue();
    info.DescriptorPoolSize = DescriptorCount;
    info.MinImageCount = 2;
    info.ImageCount = BackendFrames;
    info.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
    info.PipelineInfoMain.PipelineRenderingCreateInfo = rendering;
    info.UseDynamicRendering = true;
    info.CheckVkResultFn = CheckBackend;
    ImGui_ImplVulkan_Init(&info);
}

void ImGuiVulkanBackend::Shutdown() {
    ImGui_ImplVulkan_Shutdown();
}
