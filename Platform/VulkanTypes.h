#pragma once

#include <vulkan/vulkan_core.h>

#include <cstdint>

// The words of the engine in the ones of Vulkan: for the files of Platform/ that call it.
namespace VE::Vulkan {

// What a number of Bindings.h is in the layout of the pipelines, and when it is given its resource.
[[nodiscard]] VkDescriptorType DescriptorTypeOf(uint32_t binding);

}
