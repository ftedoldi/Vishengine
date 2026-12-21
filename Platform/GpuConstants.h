#pragma once

#include <vulkan/vulkan_core.h>

// What the device and the objects made with it agree on.
namespace VE::Gpu {

// The stages that first write an image of a window: a copy, or drawing. A submission waits for the image before them, and so does the
// first barrier of the image. See "Phase 3" in Docs/Vulkan.md.
constexpr VkPipelineStageFlags2 ImageFirstUseStages{VK_PIPELINE_STAGE_2_TRANSFER_BIT | VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT};

}
