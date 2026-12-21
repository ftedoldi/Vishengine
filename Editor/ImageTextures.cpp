#include "ImageTextures.h"

#include "Platform/GpuCommands.h"
#include "Platform/GpuDevice.h"

#include "backends/imgui_impl_vulkan.h"

#include <utility>

namespace {

// A depth image is read as a depth image, and a color one as a color one.
VkImageLayout ReadLayout(const GpuImage& image) {
    return (image.GetAspect() & VK_IMAGE_ASPECT_DEPTH_BIT) != 0 ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
}

}

ImageTextures::ImageTextures(GpuDevice& device) : _device{device} {}

ImTextureID ImageTextures::Get(const GpuImage& image) {
    const auto layout{ReadLayout(image)};
    // Even when nothing drew on it yet: what the descriptor says is what the image is when the commands that read it run.
    _device.GetCommands().Transition(image, layout);

    auto& entry{_entries[image.GetId()]};
    if (entry.Set == VK_NULL_HANDLE) {
        entry.Set = ImGui_ImplVulkan_AddTexture(image.GetView(), layout);
    }
    entry.IsUsed = true;
    return reinterpret_cast<ImTextureID>(entry.Set);
}

void ImageTextures::RemoveUnused() {
    std::erase_if(_entries, [this](auto& item) {
        Entry& entry{item.second};
        if (std::exchange(entry.IsUsed, false)) {
            return false;
        }
        // The frames in flight may still read it.
        _device.Retire([set = entry.Set] { ImGui_ImplVulkan_RemoveTexture(set); });
        return true;
    });
}

void ImageTextures::Release() {
    // From a destructor: it does not throw.
    _device.WaitIdle();
    for (const auto& [image, entry] : _entries) {
        ImGui_ImplVulkan_RemoveTexture(entry.Set);
    }
    _entries.clear();
}
