#pragma once

#include <cstdint>
#include <type_traits>

// The few numbers a shader reads that change from one dispatch to the next, one struct for each shader. OpenGL keeps them in a small
// uniform buffer written before each dispatch; Vulkan will push them into the command itself. See Docs/Vulkan.md.
namespace VE::PushConstants {

// What every Vulkan device accepts.
constexpr uint32_t MaxBytes{128};

// As in the shaders: layout (std140, binding = 3) uniform PushConstants { ... }.
constexpr uint32_t Binding{3};

// A struct that is copied into the buffer as it is. Its members are in the order of the block of the shader, at the offsets of
// std140: the code that defines the struct checks them with a static_assert.
template<typename Constants>
concept Block = std::is_trivially_copyable_v<Constants> && sizeof(Constants) <= MaxBytes;

}
