#pragma once

#include <vulkan/vulkan_core.h>

#include <cstdint>

enum class GpuBufferUsage : uint32_t;
enum class GpuFormat : uint8_t;
enum class GpuImageUsage : uint32_t;
enum class GpuPipelineKind : uint8_t;
enum class GpuTopology : uint8_t;
enum class GpuVertexFormat : uint8_t;
enum class TextureBorder : uint8_t;
enum class TextureFilter : uint8_t;
enum class TextureWrap : uint8_t;

/// @brief The words of the engine in the ones of Vulkan.
namespace VE::Vulkan {

/// @brief The stages that every pipeline of the engine may have.
constexpr VkShaderStageFlags AllShaderStages{VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT};

#pragma region Buffers

/// @brief A buffer can always be copied from and to.
[[nodiscard]] VkBufferUsageFlags ToVulkan(GpuBufferUsage usage);

/// @brief What a number of Bindings.h is in the layout of the pipelines.
[[nodiscard]] VkDescriptorType DescriptorTypeOf(uint32_t binding);

[[nodiscard]] VkFormat ToVulkan(GpuVertexFormat format);

#pragma endregion

#pragma region Images

[[nodiscard]] VkFormat ToVulkan(GpuFormat format);

/// @brief An image can always be copied from and to.
[[nodiscard]] VkImageUsageFlags ToVulkan(GpuImageUsage usage);

[[nodiscard]] VkImageAspectFlags AspectOf(GpuFormat format);

/// @brief The layout in which the shaders read an image.
[[nodiscard]] VkImageLayout ReadLayoutOf(GpuFormat format);

#pragma endregion

#pragma region Samplers

[[nodiscard]] VkFilter ToVulkan(TextureFilter filter);

/// @brief The filter between two levels of a mipmap chain.
[[nodiscard]] VkSamplerMipmapMode ToMipmapMode(TextureFilter filter);

[[nodiscard]] VkSamplerAddressMode ToVulkan(TextureWrap wrap);

[[nodiscard]] VkBorderColor ToVulkan(TextureBorder border);

#pragma endregion

#pragma region Pipelines

[[nodiscard]] VkPipelineBindPoint ToVulkan(GpuPipelineKind kind);

[[nodiscard]] VkPrimitiveTopology ToVulkan(GpuTopology topology);

#pragma endregion

}
