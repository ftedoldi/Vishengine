#pragma once

#include <vulkan/vulkan.h>

#include <string_view>

/**
 * \brief Throws when a call of Vulkan did not succeed.
 * \param result What the call returned.
 * \param call The name of the call, for the message of the error.
 */
void Check(VkResult result, std::string_view call);
