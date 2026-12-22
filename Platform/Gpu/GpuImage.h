#pragma once

#include "Platform/EnumFlags.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/VulkanMemory.h"

#include <cstdint>

/// @brief What an image is used for. It can always be copied from and to.
enum class GpuImageUsage : uint32_t {
    Sampled = 1,
    ColorAttachment = 2,
    DepthAttachment = 4,
};

template<>
inline constexpr bool VE::IsFlags<GpuImageUsage>{true};

struct GpuImageSpec {
    /// @brief In texels.
    uint32_t Width{};
    uint32_t Height{};
    GpuFormat Format{GpuFormat::RGBA8};
    /// @brief The levels of its mipmap chain, the first one included.
    uint32_t MipLevels{1};
    GpuImageUsage Usage{GpuImageUsage::Sampled};
};

/// @brief A 2D image on the GPU. One made by default holds none.
class GpuImage {
public:
    GpuImage() = default;

    /// @brief An image that holds nothing known.
    GpuImage(GpuDevice& device, const GpuImageSpec& spec);

    /// @brief An image that something else owns, e.g. one of a swapchain: it is not destroyed with this.
    [[nodiscard]] static GpuImage Wrap(GpuDevice& device, VkImage image, const GpuImageSpec& spec);

    ~GpuImage();

    GpuImage(const GpuImage&) = delete("an image has one owner");

    GpuImage& operator=(const GpuImage&) = delete("an image has one owner");

    GpuImage(GpuImage&& other) noexcept;

    GpuImage& operator=(GpuImage&& other) noexcept;

#pragma region Getters

    /// @brief A number that no other image of the device has or had, also when its handle comes back. 0 for an empty one.
    [[nodiscard]] uint64_t GetId() const;

    [[nodiscard]] VkImage GetHandle() const;

    /// @brief The view of all of it.
    [[nodiscard]] VkImageView GetView() const;

    [[nodiscard]] GpuFormat GetFormat() const;

    [[nodiscard]] uint32_t GetWidth() const;

    [[nodiscard]] uint32_t GetHeight() const;

    [[nodiscard]] uint32_t GetMipLevels() const;

    [[nodiscard]] bool IsDepth() const;

    /// @brief Whether a shader can read it.
    [[nodiscard]] bool IsSampled() const;

    [[nodiscard]] bool IsEmpty() const;

#pragma endregion

private:
    GpuImage(GpuDevice& device, const GpuImageSpec& spec, VE::Vulkan::UniqueImage image);

    // Lets go of the image, which commands that were recorded may still use.
    void _release();

    GpuDevice* _device{nullptr};

    uint64_t _id{0};

    GpuImageSpec _spec{};

    VE::Vulkan::UniqueImage _image{};

    VE::Vulkan::Unique<VkImageView> _view{};
};
