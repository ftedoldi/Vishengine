#pragma once

#include <vulkan/vulkan_core.h>

// The formats of what the scene is drawn on: the framebuffers (Platform/Framebuffer.h) have them, and the pipelines that draw on them are
// made for them. 3 channels are stored in 4 and 24 bits of depth in a 32-bit float, as the GPUs do not all draw on the others.
namespace VE::RenderFormats {

constexpr VkFormat Color{VK_FORMAT_R8G8B8A8_UNORM};

constexpr VkFormat Depth{VK_FORMAT_D32_SFLOAT};

// What the picker writes: the number of an instance, 0 for none.
constexpr VkFormat Identifier{VK_FORMAT_R32_UINT};

}
