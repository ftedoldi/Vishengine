#pragma once

#include <vulkan/vulkan_core.h>

#include <cstdint>
#include <optional>

/**
 * \brief The part of the render target that is drawn on, and which sides of the triangles are. They stay in the next
 *  command buffer.
 */
class GpuRasterState {
public:
    /**
     * \brief Chooses the part of the render target that is drawn on. It is the whole of it until this is called.
     * \param x Where the part begins, in texels from the left.
     * \param y Where the part begins, in texels from the bottom.
     * \param width The width of the part, in texels.
     * \param height The height of the part, in texels.
     */
    void SetViewport(int32_t x, int32_t y, uint32_t width, uint32_t height);

    /**
     * \brief Makes the next draws go on the whole render target.
     */
    void ResetViewport();

    /**
     * \brief Chooses whether the draws leave out the triangles that show their back, as they do until this is called.
     * \param cull Whether to leave them out.
     */
    void SetCullBackFaces(bool cull);

#pragma region Recording

    /**
     * \brief Takes note that the command buffer has none of it: another one was begun, or something else set its own.
     */
    void Invalidate();

    /**
     * \brief Records what the next draw lacks.
     * \param commandBuffer The command buffer to record in.
     * \param targetSize The size of the render target, in texels.
     */
    void Push(VkCommandBuffer commandBuffer, VkExtent2D targetSize);

#pragma endregion

private:
    // With y up, as it was given. None: the whole target.
    std::optional<VkRect2D> _viewport{};

    bool _cullsBackFaces{true};

    bool _isViewportPushed{false};

    bool _isCullPushed{false};
};
