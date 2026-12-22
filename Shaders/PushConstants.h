#pragma once

#include <cstdint>
#include <type_traits>

/// @brief The few numbers a shader reads that change from one dispatch to the next: one struct for each shader. See Docs/Vulkan.md.
namespace VE::PushConstants {

/// @brief What every Vulkan device accepts.
constexpr uint32_t MaxBytes{128};

/// @brief A struct with the members of the block PushConstants of a shader, in the same order and at the offsets of std140.
template<typename Constants>
concept Block = std::is_trivially_copyable_v<Constants> && sizeof(Constants) <= MaxBytes;

}
