#pragma once

#include <vulkan/vulkan_core.h>

#include <cstddef>
#include <cstdint>
#include <limits>

// What the device and the objects made with it agree on.
namespace VE::Gpu {

// How many frames the CPU may be ahead of the GPU.
constexpr uint32_t FramesInFlight{2};

// For the bytes of a buffer that are bound: all of them, from the offset on.
constexpr std::size_t WholeBuffer{std::numeric_limits<std::size_t>::max()};

// The staging memory is made in chunks of this size, or of the size of what is sent when that is larger.
constexpr std::size_t StagingChunkBytes{16u << 20};

// When the commands being recorded read more staging memory than this, they are sent and waited for before more is allocated: a load
// of many assets does not hold all of them in memory at once.
constexpr std::size_t MaxPendingStagingBytes{64u << 20};

// How many buffers of vertices a draw can read, each bound at a number from 0.
constexpr uint32_t MaxVertexBuffers{3};

// The stages that first write an image of a window: a copy, or drawing. A submission waits for the image before them, and so does the
// first barrier of the image. See "Phase 3" in Docs/Vulkan.md.
constexpr VkPipelineStageFlags2 ImageFirstUseStages{VK_PIPELINE_STAGE_2_TRANSFER_BIT | VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT};

}
