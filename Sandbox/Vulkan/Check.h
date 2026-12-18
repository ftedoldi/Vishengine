#pragma once

#include <vulkan/vulkan.h>

#include <string_view>

// Most Vulkan functions return a result, and nothing happens by itself when it is not a success: this throws, naming the call.
// OpenGL keeps its errors in a global that glGetError reads.
void Check(VkResult result, std::string_view call);
