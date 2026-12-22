#pragma once

#include <vulkan/vulkan_core.h>

#include <string_view>

namespace VE::Vulkan {

/**
 * \brief Throws when a call of Vulkan did not succeed, for the failures that a frame cannot go on from.
 * \param result What the call returned. Anything but VK_SUCCESS is a failure.
 * \param call The name of the function, for the message of the exception.
 */
void Check(VkResult result, std::string_view call);

}
