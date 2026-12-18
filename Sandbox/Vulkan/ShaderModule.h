#pragma once

#include <vulkan/vulkan.h>

#include <string_view>

// A shader as the driver takes it: the SPIR-V from the Shaders folder next to the executable, in an object that is destroyed once the
// pipeline is made. OpenGL compiles the GLSL text of a shader when the program is made (Shaders/Shader.cpp).
[[nodiscard]] VkShaderModule CreateShaderModule(VkDevice device, std::string_view file);
