#pragma once

#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/GpuSampler.h"

#include <vulkan/vulkan_core.h>

#include <cstdint>

// The words of the engine in the ones of Vulkan, for the files that call it: the ones of Platform/, and the backend of the editor.
namespace VE::Vulkan {

// What a number of Bindings.h is in the layout of the pipelines, and when it is given its resource.
[[nodiscard]] VkDescriptorType DescriptorTypeOf(uint32_t binding);

[[nodiscard]] VkFormat ToVulkan(GpuFormat format);

[[nodiscard]] VkFilter ToVulkan(TextureFilter filter);

// The filter between two levels of a mipmap chain.
[[nodiscard]] VkSamplerMipmapMode ToMipmapMode(TextureFilter filter);

[[nodiscard]] VkSamplerAddressMode ToVulkan(TextureWrap wrap);

[[nodiscard]] VkBorderColor ToVulkan(TextureBorder border);

}
