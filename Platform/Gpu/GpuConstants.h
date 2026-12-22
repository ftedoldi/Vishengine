#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>

/**
 * \brief What the device and the objects made with it agree on.
 */
namespace VE::Gpu {

/**
 * \brief How many frames the CPU may be ahead of the GPU.
 */
constexpr uint32_t FramesInFlight{2};

/**
 * \brief The number of bytes to bind for all that a buffer holds after the offset.
 */
constexpr std::size_t WholeBuffer{std::numeric_limits<std::size_t>::max()};

/**
 * \brief How many buffers of vertices a draw can read, each bound at a number from 0.
 */
constexpr uint32_t MaxVertexBuffers{3};

/**
 * \brief How many images of colors can be drawn on at once.
 */
constexpr uint32_t MaxColorImages{4};

/**
 * \brief How many groups a dispatch can have in each direction, on any device.
 */
constexpr uint32_t MaxDispatchGroups{65535};

}
