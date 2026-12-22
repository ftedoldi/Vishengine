#pragma once

#include "Platform/Gpu/GpuBindingLayout.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "Shaders/PushConstants.h"

#include <vulkan/vulkan_core.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

/**
 * \brief The pipeline of the next draws, the one of the next dispatches, and their push constants. They stay in the
 *  next command buffer.
 */
class GpuPipelineState {
public:
#pragma region Use

    /**
     * \brief Chooses the pipeline of the next draws or of the next dispatches, by its kind.
     * \param pipeline The pipeline to use.
     */
    void Use(const GpuPipeline& pipeline);

    /**
     * \brief Stops using a pipeline: the next draw or dispatch needs another.
     * \param pipeline The pipeline. One that is not in use changes nothing.
     */
    void Unbind(const GpuPipeline& pipeline);

    /**
     * \brief Sets the push constants of the next draws and dispatches.
     * \param bytes The values of the block PushConstants: at most VE::PushConstants::MaxBytes, and a multiple of 4.
     */
    void SetPushConstants(std::span<const std::byte> bytes);

    /**
     * \brief Tells whether a pipeline is in use.
     * \param kind Whether to look for the one of the draws or the one of the dispatches.
     * \return Whether there is one of that kind.
     */
    [[nodiscard]] bool HasPipeline(GpuPipelineKind kind) const;

#pragma endregion

#pragma region Recording

    /**
     * \brief Takes note that the command buffer has none of them: another one was begun, or something else bound its
     *  own.
     */
    void Invalidate();

    /**
     * \brief Records what the next draw or dispatch lacks. A pipeline of its kind must be in use.
     * \param commandBuffer The command buffer to record in.
     * \param layout The layout of the pipelines.
     * \param kind Whether a draw or a dispatch comes next.
     */
    void Push(VkCommandBuffer commandBuffer, const GpuBindingLayout& layout, GpuPipelineKind kind);

#pragma endregion

private:
    // The index is the GpuPipelineKind.
    std::array<VkPipeline, 2> _pipelines{};

    // The ones that the command buffer has.
    std::array<VkPipeline, 2> _pushedPipelines{};

    std::array<std::byte, VE::PushConstants::MaxBytes> _constants{};

    std::size_t _constantBytes{0};

    bool _areConstantsPushed{false};
};
