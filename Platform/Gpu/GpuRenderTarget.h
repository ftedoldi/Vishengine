#pragma once

#include "Platform/Gpu/GpuConstants.h"
#include "Platform/Gpu/GpuImage.h"
#include "Platform/Gpu/GpuImageLayouts.h"
#include "Platform/Gpu/GpuImageRef.h"

#include <glm/vec4.hpp>
#include <vulkan/vulkan_core.h>

#include <array>
#include <cstdint>
#include <optional>
#include <span>

/**
 * \brief What to clear a render target to. What is not given is not cleared.
 */
struct GpuClear {
    /**
     * \brief The color of each image of colors. One of unsigned integers takes the numbers without their fractions.
     */
    std::optional<glm::vec4> Color{};

    /**
     * \brief The depth, from 0 for the nearest to 1 for the farthest.
     */
    std::optional<float> Depth{};
};

/**
 * \brief The images that are drawn on, and the scope that the draws are recorded in. See "Phase 2" and "Review" in
 *  Docs/Vulkan.md.
 */
class GpuRenderTarget {
public:
#pragma region Images

    /**
     * \brief Chooses the images that are drawn on, all of the same size. The scope must not be open.
     * \param colors The images of colors, at most VE::Gpu::MaxColorImages.
     * \param depth The image of depths, null for none.
     */
    void Set(std::span<const GpuImage* const> colors, const GpuImage* depth);

    /**
     * \brief Leaves no image to draw on, and nothing to clear. The scope must not be open.
     */
    void Reset();

    /**
     * \brief Tells whether an image is drawn on.
     * \param image The image to look for.
     * \return Whether the image is one of the render target.
     */
    [[nodiscard]] bool Has(VkImage image) const;

    /**
     * \brief Tells whether there is nothing to draw on.
     * \return Whether the render target has no image.
     */
    [[nodiscard]] bool IsEmpty() const;

    /**
     * \brief Tells how large the images are. There must be at least one.
     * \return The size, in texels.
     */
    [[nodiscard]] VkExtent2D GetSize() const;

#pragma endregion

#pragma region Scope

    /**
     * \brief Makes the next scope begin with a clear. One that is asked for after another adds to it. The scope must
     *  not be open.
     * \param clear What to clear the images to.
     */
    void Clear(const GpuClear& clear);

    /**
     * \brief Begins the scope, when it is not open. There must be an image to draw on.
     * \param commandBuffer The command buffer to record in.
     * \param layouts The layouts of the images, which it keeps up to date.
     */
    void Begin(VkCommandBuffer commandBuffer, GpuImageLayouts& layouts);

    /**
     * \brief Ends the scope, when it is open, and leaves as the shaders read them the images that they can read.
     * \param commandBuffer The command buffer to record in.
     * \param layouts The layouts of the images, which it keeps up to date.
     */
    void End(VkCommandBuffer commandBuffer, GpuImageLayouts& layouts);

    /**
     * \brief Tells whether the scope is open.
     * \return Whether it was begun and not ended yet.
     */
    [[nodiscard]] bool IsOpen() const;

    /**
     * \brief Tells whether a clear was asked for that no scope has done yet.
     * \return Whether the next scope clears.
     */
    [[nodiscard]] bool HasPendingClear() const;

    /**
     * \brief Counts the scopes.
     * \return How many scopes were begun until now.
     */
    [[nodiscard]] uint64_t GetScopeCount() const;

#pragma endregion

private:
    struct Image {
        GpuImageRef Ref{};
        VkExtent2D Size{};
        bool IsSampled{false};
    };

    [[nodiscard]] static Image _describe(const GpuImage& image);

    [[nodiscard]] std::span<const Image> _getColors() const;

    std::array<Image, VE::Gpu::MaxColorImages> _colors{};

    std::size_t _colorCount{0};

    std::optional<Image> _depth{};

    std::optional<GpuClear> _pendingClear{};

    bool _isOpen{false};

    uint64_t _scopeCount{0};
};
