#pragma once

#include <vulkan/vulkan.h>

#include <string_view>

/**
 * \brief Reads a compiled shader. It throws when the file cannot be read or is not SPIR-V.
 * \param device The device to make the shader on.
 * \param file The name of the SPIR-V file, in the folder of the shaders.
 * \return The shader. Who calls destroys it, and may do so as soon as the pipeline is made.
 */
[[nodiscard]] VkShaderModule CreateShaderModule(VkDevice device, std::string_view file);
