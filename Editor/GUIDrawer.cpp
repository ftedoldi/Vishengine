#include "GUIDrawer.h"

#include "Editor/EditorTheme.h"
#include "Platform/GpuCommands.h"
#include "Platform/GpuDevice.h"
#include "Platform/GpuSwapchain.h"
#include "Platform/Paths.h"
#include "Platform/VulkanCheck.h"

#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_vulkan.h"
#include "imgui.h"
#include "ImGuizmo.h"

#include <algorithm>
#include <array>

namespace {

// The descriptors that the backend of ImGui can hand out for images: one for each texture of the editor, and the font.
constexpr uint32_t DescriptorCount{64};

// The frames of the backend that can be drawn at once.
constexpr uint32_t BackendFrames{3};

void CheckBackend(const VkResult result) {
    VE::Vulkan::Check(result, "ImGui Vulkan backend");
}

}

GUIDrawer::GUIDrawer(GpuDevice& device,
                     GpuSwapchain& swapchain,
                     GLFWwindow* const window,
                     const FramebufferStore* const framebuffers,
                     const EditorViewports& viewports,
                     const std::filesystem::path& assetsRoot)
    : _device{device},
      _swapchain{swapchain},
      _colorFormat{swapchain.GetFormat()},
      _textures{device},
      _editorLayer{framebuffers, &_textures, viewports, assetsRoot}
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io{ImGui::GetIO()};
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    // Windows can only be undocked by dragging their tab, not their empty area.
    io.ConfigWindowsMoveFromTitleBarOnly = true;

    // Keep the dock layout next to the executable rather than in whatever the working directory happens to be.
    _layoutFilePath = Paths::ToUtf8(Paths::GetExecutableDirectory() / "editor_layout.ini");
    io.IniFilename = _layoutFilePath.c_str();

    // Scale the UI on high-DPI monitors.
    float xScale{1.f};
    float yScale{1.f};
    glfwGetWindowContentScale(window, &xScale, &yScale);
    EditorTheme::LoadFonts();
    EditorTheme::Apply(std::max(xScale, yScale));

    ImGui_ImplGlfw_InitForVulkan(window, true);

    // ImGui draws inside a rendering scope that GpuCommands begins on the image of the window: no render pass, only the format.
    const VkPipelineRenderingCreateInfo rendering{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .colorAttachmentCount = 1,
        .pColorAttachmentFormats = &_colorFormat,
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

GUIDrawer::~GUIDrawer() {
    // Its descriptors are the backend's: freed before it goes.
    _textures.Release();
    ImGui_ImplVulkan_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

#pragma region Frame

// Not static: the ImGui context is the one that this object made.
// NOLINTNEXTLINE(readability-convert-member-functions-to-static)
void GUIDrawer::BeginFrame() {
    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    ImGuizmo::BeginFrame();
}

void GUIDrawer::DrawUI(entt::registry& registry, entt::dispatcher& dispatcher) {
    // The scene has already been rendered into the offscreen framebuffers by this point,
    // so the panels display this frame's images.
    _editorLayer.OnRender(dispatcher, registry);
}

void GUIDrawer::Render() {
    ImGui::Render();

    // None while the window has no size.
    const auto* const windowImage{_swapchain.GetImage()};
    if (windowImage == nullptr) {
        return;
    }
    auto& commands{_device.GetCommands()};
    const std::array colors{windowImage};
    commands.SetRenderTarget(colors, nullptr);
    commands.SetViewport(0, 0, windowImage->GetWidth(), windowImage->GetHeight());
    const auto& clearColor{EditorTheme::Colors::BackgroundDark};
    commands.ClearRenderTarget({.Color = VkClearColorValue{.float32 = {clearColor.x, clearColor.y, clearColor.z, 1.f}}});
    // The viewport, the scissor and the pipeline are ImGui's, set by its own commands.
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), commands.BeginRenderingForOthers());
}

#pragma endregion
