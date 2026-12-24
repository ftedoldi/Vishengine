#pragma once

#include <cstdint>
#include <type_traits>

/**
 * \brief The few numbers that a shader reads and that change from one dispatch or draw to the next: a struct for each
 *  shader. See Docs/Rendering.md.
 */
namespace VE::PushConstants {

/**
 * \brief The most bytes that the push constants of a shader take: what every Vulkan device accepts.
 */
constexpr uint32_t MaxBytes{128};

/**
 * \brief What can be the push constants of a shader: a struct with the members of its block PushConstants, in the same
 *  order and at the offsets of std140.
 * \tparam Constants The type of the struct.
 */
template<typename Constants>
concept Block = std::is_trivially_copyable_v<Constants> && sizeof(Constants) <= MaxBytes;

}
