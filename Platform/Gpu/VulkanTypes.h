#pragma once

#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "Platform/Gpu/GpuSampler.h"

#include <vulkan/vulkan_core.h>

#include <cstdint>

/**
 * \brief The words of the engine in the ones of Vulkan.
 */
namespace VE::Vulkan {

/**
 * \brief The stages that every pipeline of the engine may have.
 */
constexpr VkShaderStageFlags AllShaderStages{VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT};

#pragma region Buffers

/**
 * \brief Translates the use of a buffer. Copying from it and to it is always part of it.
 * \param usage What the buffer is used for.
 * \return The use, as Vulkan says it.
 */
[[nodiscard]] VkBufferUsageFlags ToVulkan(GpuBufferUsage usage);

/**
 * \brief Tells what a number of Bindings.h is in the layout of the pipelines.
 * \param binding The number to ask about.
 * \return The type of the resource at that number.
 */
[[nodiscard]] VkDescriptorType DescriptorTypeOf(uint32_t binding);

/**
 * \brief Translates the format of an attribute of the vertices.
 * \param format What a buffer of vertices holds for each vertex.
 * \return The format, as Vulkan says it.
 */
[[nodiscard]] VkFormat ToVulkan(GpuVertexFormat format);

#pragma endregion

#pragma region Images

/**
 * \brief Translates the format of an image.
 * \param format What a texel of the image holds.
 * \return The format, as Vulkan says it.
 */
[[nodiscard]] VkFormat ToVulkan(GpuFormat format);

/**
 * \brief Translates the use of an image. Copying from it and to it is always part of it.
 * \param usage What the image is used for.
 * \return The use, as Vulkan says it.
 */
[[nodiscard]] VkImageUsageFlags ToVulkan(GpuImageUsage usage);

/**
 * \brief Tells which part of an image its commands are about: the colors or the depths.
 * \param format The format of the image.
 * \return The part that an image of this format has.
 */
[[nodiscard]] VkImageAspectFlags AspectOf(GpuFormat format);

/**
 * \brief Tells the layout in which the shaders read an image.
 * \param format The format of the image.
 * \param usage What the image is used for.
 * \return The layout for such an image.
 */
[[nodiscard]] VkImageLayout ReadLayoutOf(GpuFormat format, GpuImageUsage usage);

#pragma endregion

#pragma region Samplers

/**
 * \brief Translates a filter between the texels of an image.
 * \param filter What is read between the texels.
 * \return The filter, as Vulkan says it.
 */
[[nodiscard]] VkFilter ToVulkan(TextureFilter filter);

/**
 * \brief Translates a filter between two levels of a mipmap chain.
 * \param filter What is read between the levels.
 * \return The filter, as Vulkan says it.
 */
[[nodiscard]] VkSamplerMipmapMode ToMipmapMode(TextureFilter filter);

/**
 * \brief Translates what is read outside an image.
 * \param wrap What is read there.
 * \return The mode, as Vulkan says it.
 */
[[nodiscard]] VkSamplerAddressMode ToVulkan(TextureWrap wrap);

/**
 * \brief Translates the color of the border of an image.
 * \param border The color that is read there.
 * \return The color, as Vulkan says it.
 */
[[nodiscard]] VkBorderColor ToVulkan(TextureBorder border);

#pragma endregion

#pragma region Pipelines

/**
 * \brief Translates what a pipeline is run by.
 * \param kind Whether it is a draw or a dispatch.
 * \return The place where a pipeline of this kind is bound.
 */
[[nodiscard]] VkPipelineBindPoint ToVulkan(GpuPipelineKind kind);

/**
 * \brief Translates what the vertices of a draw make.
 * \param topology Whether they make triangles or lines.
 * \return The topology, as Vulkan says it.
 */
[[nodiscard]] VkPrimitiveTopology ToVulkan(GpuTopology topology);

/**
 * \brief Gives which depths pass a test.
 * \param test The test.
 * \return How a depth is compared with the one that is there.
 */
[[nodiscard]] VkCompareOp ToVulkan(GpuDepthTest test);

#pragma endregion

}
