#pragma once

#include "Platform/Gpu/VulkanCheck.h"
#include "Platform/Gpu/VulkanHandles.h"

#include <vulkan/vulkan_core.h>

#include <cstdint>
#include <string_view>
#include <type_traits>
#include <vector>

/**
 * \brief The two shapes that most functions of Vulkan have: the ones that make an object, and the ones that fill a
 *  list.
 */
namespace VE::Vulkan {

/**
 * \brief Makes an object of a device with one of the vkCreate... functions. Throws when it fails.
 * \tparam Handle The type of the object.
 * \tparam Info The type of the struct that describes the object.
 * \param call The name of the function, for the message of the exception.
 * \param create The function.
 * \param device The Vulkan device. It outlives the object.
 * \param info What the object is like.
 * \return The object, with its owner.
 */
template<typename Handle, typename Info>
[[nodiscard]] Unique<Handle> Create(std::string_view call, VkResult (*create)(VkDevice, const Info*, const VkAllocationCallbacks*, Handle*), VkDevice device,
                                    const Info& info);

/**
 * \brief Finds all that one of the vkEnumerate... or vkGet... functions lists. Throws when it fails.
 * \tparam Element The type of what is listed.
 * \tparam Function The type of the function.
 * \tparam Arguments The types of what the function takes before the count and the elements.
 * \param call The name of the function, for the message of the exception.
 * \param list The function.
 * \param arguments What the function takes before the count and the elements.
 * \return All the elements.
 */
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
