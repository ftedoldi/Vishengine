#pragma once

#include <vulkan/vulkan_core.h>

#include <string_view>

namespace VE::Vulkan {

// Most Vulkan functions return a result, and nothing happens by itself when it is not a success. A call that fails is not one that the
// frame goes on from (the device is lost, the memory is out): this throws, naming the call, and the application ends.
void Check(VkResult result, std::string_view call);

}
