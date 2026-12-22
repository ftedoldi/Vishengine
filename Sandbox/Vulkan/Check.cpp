#include "Check.h"

#include <vulkan/vk_enum_string_helper.h>

#include <format>
#include <stdexcept>

void Check(const VkResult result, const std::string_view call) {
    if (result != VK_SUCCESS) {
        throw std::runtime_error(std::format("{} failed: {}", call, string_VkResult(result)));
    }
}
