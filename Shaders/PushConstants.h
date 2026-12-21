#pragma once

#include <cstdint>
#include <type_traits>

// The few numbers a shader reads that change from one dispatch to the next, one struct for each shader. They are pushed into the command
// buffer itself (the push constants of Vulkan), where OpenGL had them as uniforms. See Docs/Vulkan.md.
namespace VE::PushConstants {

// What every Vulkan device accepts.
constexpr uint32_t MaxBytes{128};

// A struct that is copied into the command as it is. Its members are in the order of the block of the shader, at the offsets of
// std140: the code that defines the struct checks them with a static_assert.
template<typename Constants>
concept Block = std::is_trivially_copyable_v<Constants> && sizeof(Constants) <= MaxBytes;

}
