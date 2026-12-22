#pragma once

#include <vulkan/vulkan_core.h>

#include <cstdint>
#include <optional>

/// @brief The part of the render target that is drawn on, and which sides of the triangles are. They stay in the next command buffer.
class GpuRasterState {
public:
    /// @brief The part of the render target that is drawn on, in texels, with y up: x and y are of its lower left corner.
    void SetViewport(int32_t x, int32_t y, uint32_t width, uint32_t height);

    /// @brief The whole render target is drawn on.
    void ResetViewport();

    /// @brief Whether the triangles that show their back are left out, as they are until it is set.
    void SetCullBackFaces(bool cull);

#pragma region Recording

    /// @brief The command buffer has none of it: another one was begun, or something else set its own.
    void Invalidate();

    /// @brief Records what the next draw lacks.
    /// @param targetSize The size of the render target, in texels.
    void Push(VkCommandBuffer commandBuffer, VkExtent2D targetSize);

#pragma endregion

private:
    // With y up, as it was given. None: the whole target.
    std::optional<VkRect2D> _viewport{};

    bool _cullsBackFaces{true};

    bool _isViewportPushed{false};

    bool _isCullPushed{false};
};
