#include "ImageTextures.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/VulkanTypes.h"

#include "backends/imgui_impl_vulkan.h"

#include <utility>

ImageTextures::ImageTextures(GpuDevice& device) : _device{device} {}

ImTextureID ImageTextures::Get(const GpuImage& image) {
    // Even when nothing drew on it yet: what the descriptor says is what the image is when the commands that read it run.
    _device.GetCommands().PrepareToSample(image);

    auto& entry{_entries[image.GetId()]};
    if (entry.Set == VK_NULL_HANDLE) {
        entry.Set = ImGui_ImplVulkan_AddTexture(image.GetView(), VE::Vulkan::ReadLayoutOf(image.GetFormat()));
    }
    entry.IsUsed = true;
    return reinterpret_cast<ImTextureID>(entry.Set);
}

void ImageTextures::RemoveUnused() {
    for (const auto& [_, entry] : _entries) {
        if (!entry.IsUsed) {
            // The frames in flight may still read it.
            _device.Retire([set = entry.Set] { ImGui_ImplVulkan_RemoveTexture(set); });
        }
    }
    std::erase_if(_entries, [](const auto& item) { return !item.second.IsUsed; });
    for (auto& [_, entry] : _entries) {
        entry.IsUsed = false;
    }
}

void ImageTextures::Release() {
    // From a destructor: it does not throw.
    _device.WaitIdle();
    for (const auto& [image, entry] : _entries) {
        ImGui_ImplVulkan_RemoveTexture(entry.Set);
    }
    _entries.clear();
}
