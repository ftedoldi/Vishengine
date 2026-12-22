#pragma once

#include "Platform/Gpu/GpuImageRef.h"

#include <ankerl/unordered_dense.h>
#include <vulkan/vulkan_core.h>

#include <cstdint>

namespace VE::Gpu {

/**
 * \brief Records the change of some levels of an image from a layout to another, after what was done with them in the
 *  first.
 * \param commandBuffer The command buffer to record in, outside of the scope of a render target.
 * \param image The image to change.
 * \param firstLevel The first level to change, 0 for the largest one.
 * \param levels How many levels to change.
 * \param from The layout that the levels have. With VK_IMAGE_LAYOUT_UNDEFINED what they hold is lost.
 * \param to The layout that the levels get.
 */
void RecordLayoutChange(VkCommandBuffer commandBuffer, const GpuImageRef& image, uint32_t firstLevel, uint32_t levels, VkImageLayout from, VkImageLayout to);

}

/**
 * \brief The layout of every image as the commands recorded so far leave it: how its texels are arranged for what is
 *  done with them. See "Phase 2" in Docs/Vulkan.md.
 */
class GpuImageLayouts {
public:
    /**
     * \brief Records the change of an image to a layout, when it has another.
     * \param commandBuffer The command buffer to record in, outside of the scope of a render target.
     * \param image The image to change.
     * \param layout The layout that the image gets.
     */
    void Transition(VkCommandBuffer commandBuffer, const GpuImageRef& image, VkImageLayout layout);

    /**
     * \brief Takes note of the layout that other commands, not recorded here, left an image in.
     * \param image The image that changed.
     * \param layout The layout that the image has now.
     */
    void Set(VkImage image, VkImageLayout layout);

    /**
     * \brief Forgets an image that is destroyed, or whose contents are not needed any more.
     * \param image The image to forget.
     */
    void Forget(VkImage image);

#pragma region Getters

    /**
     * \brief Tells the layout that an image has after the commands recorded so far.
     * \param image The image to ask about.
     * \return The layout, VK_IMAGE_LAYOUT_UNDEFINED for an image that is not known.
     */
    [[nodiscard]] VkImageLayout Get(VkImage image) const;

    /**
     * \brief Counts the changes of layout.
     * \return How many changes Transition() recorded until now.
     */
    [[nodiscard]] uint64_t GetTransitionCount() const;

#pragma endregion

private:
    ankerl::unordered_dense::map<VkImage, VkImageLayout> _layouts{};

    uint64_t _transitionCount{0};
};
