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

/// @brief What to clear a render target to. What is not given is not cleared.
struct GpuClear {
    /// @brief Of each of its color images. One of unsigned integers takes the numbers without their fractions.
    std::optional<glm::vec4> Color{};
    std::optional<float> Depth{};
};

/// @brief The images that are drawn on, and the scope (vkCmdBeginRendering) in which the draws are recorded.
/// @see "Phase 2" and "Review" in Docs/Vulkan.md.
class GpuRenderTarget {
public:
#pragma region Images

    /// @param colors At most VE::Gpu::MaxColorImages. The first one gives the size.
    /// @param depth Null for none.
    /// @pre No scope is open.
    void Set(std::span<const GpuImage* const> colors, const GpuImage* depth);

    /// @brief No image is drawn on.
    void Reset();

    [[nodiscard]] bool Has(VkImage image) const;

    [[nodiscard]] bool IsEmpty() const;

    /// @brief In texels.
    [[nodiscard]] VkExtent2D GetSize() const;

#pragma endregion

#pragma region Scope

    /// @brief The next scope begins with a clear. One that is asked after another adds to it.
    /// @pre No scope is open.
    void Clear(const GpuClear& clear);

    /// @brief Begins the scope, if it is not open.
    void Begin(VkCommandBuffer commandBuffer, GpuImageLayouts& layouts);

    /// @brief Ends the scope, if it is open, and leaves its images as the shaders read them.
    void End(VkCommandBuffer commandBuffer, GpuImageLayouts& layouts);

    [[nodiscard]] bool IsOpen() const;

    /// @brief Whether a clear was asked that no scope has done yet.
    [[nodiscard]] bool HasPendingClear() const;

    /// @brief How many scopes were begun.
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
