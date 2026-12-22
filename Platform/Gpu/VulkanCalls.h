#pragma once

#include "Platform/Gpu/VulkanCheck.h"
#include "Platform/Gpu/VulkanHandles.h"

#include <vulkan/vulkan_core.h>

#include <cstdint>
#include <string_view>
#include <type_traits>
#include <vector>

/// @brief The two shapes that most functions of Vulkan have: the ones that make an object, and the ones that fill a list.
namespace VE::Vulkan {

/// @brief What a vkCreate... function of a device makes, with an owner.
/// @param call The name of the function, for the exception that is thrown when it fails.
template<typename Handle, typename Info>
[[nodiscard]] Unique<Handle> Create(std::string_view call, VkResult (*create)(VkDevice, const Info*, const VkAllocationCallbacks*, Handle*), VkDevice device,
                                    const Info& info);

/// @brief All the elements that a vkEnumerate... or vkGet... function lists.
/// @param call The name of the function, for the exception that is thrown when it fails.
/// @param arguments What the function takes before the count and the elements.
template<typename Element, typename Function, typename... Arguments>
[[nodiscard]] std::vector<Element> Enumerate(std::string_view call, Function list, Arguments... arguments);

}

template<typename Handle, typename Info>
VE::Vulkan::Unique<Handle> VE::Vulkan::Create(const std::string_view call, VkResult (*const create)(VkDevice, const Info*, const VkAllocationCallbacks*, Handle*),
                                              const VkDevice device, const Info& info) {
    Handle handle{};
    Check(create(device, &info, nullptr, &handle), call);
    return Unique<Handle>{handle, DeviceDeleter{device}};
}

template<typename Element, typename Function, typename... Arguments>
std::vector<Element> VE::Vulkan::Enumerate(const std::string_view call, Function list, Arguments... arguments) {
    uint32_t count{};
    const auto ask{[&](Element* const elements) {
        if constexpr (std::is_void_v<std::invoke_result_t<Function, Arguments..., uint32_t*, Element*>>) {
            list(arguments..., &count, elements);
        } else {
            Check(list(arguments..., &count, elements), call);
        }
    }};
    // Without elements it says how many they are.
    ask(nullptr);
    std::vector<Element> elements(count);
    ask(elements.data());
    elements.resize(count);
    return elements;
}
