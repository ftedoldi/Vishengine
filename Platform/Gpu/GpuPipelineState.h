#pragma once

#include "Platform/Gpu/VulkanForward.h"
#include "Shaders/PushConstants.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

class GpuBindingLayout;
class GpuPipeline;
enum class GpuPipelineKind : uint8_t;

/// @brief The pipeline of the next draws, the one of the next dispatches, and their push constants. They stay in the next command buffer.
class GpuPipelineState {
public:
#pragma region Use

    void Use(const GpuPipeline& pipeline);

    /// @brief A pipeline is in use no more: the next draw or dispatch needs another.
    void Unbind(const GpuPipeline& pipeline);

    /// @param bytes The values of the block PushConstants: at most VE::PushConstants::MaxBytes, and a multiple of 4.
    void SetPushConstants(std::span<const std::byte> bytes);

    [[nodiscard]] bool HasPipeline(GpuPipelineKind kind) const;

#pragma endregion

#pragma region Recording

    /// @brief The command buffer has none of them: another one was begun, or something else bound its own.
    void Invalidate();

    /// @brief Records what the next draw or dispatch lacks.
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
