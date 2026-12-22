#pragma once

#include <vulkan/vulkan_core.h>

#include <string_view>

namespace VE::Vulkan {

/// @brief Throws when a call of Vulkan did not succeed, which is nothing that a frame goes on from.
/// @param call The name of the function, for the message.
void Check(VkResult result, std::string_view call);

}
