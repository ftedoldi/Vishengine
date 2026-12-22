#include "VulkanCheck.h"

#include <vulkan/vk_enum_string_helper.h>

#include <format>
#include <stdexcept>

namespace VE::Vulkan {

void Check(const VkResult result, const std::string_view call) {
    if (result != VK_SUCCESS) {
        throw std::runtime_error(std::format("{} failed: {}", call, string_VkResult(result)));
    }
}

}
