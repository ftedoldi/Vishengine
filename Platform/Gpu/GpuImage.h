#pragma once

#include "Platform/Gpu/GpuFormat.h"

#include <vulkan/vulkan_core.h>

#include <cstdint>
#include <utility>

struct VmaAllocation_T;

class GpuDevice;

// What an image is used for. It can always be copied from and to.
enum class GpuImageUsage : uint32_t {
    Sampled = 1,
    ColorAttachment = 2,
    DepthAttachment = 4,
};

[[nodiscard]] constexpr GpuImageUsage operator|(const GpuImageUsage first, const GpuImageUsage second) {
    return static_cast<GpuImageUsage>(std::to_underlying(first) | std::to_underlying(second));
}

struct GpuImageSpec {
    uint32_t Width{};
    uint32_t Height{};
    GpuFormat Format{GpuFormat::RGBA8};
    // The levels of its mipmap chain, the first one included.
    uint32_t MipLevels{1};
    GpuImageUsage Usage{GpuImageUsage::Sampled};
};

// A 2D image on the GPU, and a view of all of it. One made by default holds none. The commands know its layout (how the GPU arranges its
// texels for a use: drawing on it, sampling it, copying it). OpenGL: a texture or a renderbuffer.
class GpuImage {
public:
    GpuImage() = default;

    // Holds nothing known.
    GpuImage(GpuDevice& device, const GpuImageSpec& spec);

    // An image that something else owns, e.g. one of a swapchain: it is not destroyed with this.
    [[nodiscard]] static GpuImage Wrap(GpuDevice& device, VkImage image, VkImageView view, GpuFormat format, uint32_t width, uint32_t height);

    ~GpuImage();

    GpuImage(const GpuImage&) = delete("an image has one owner");

    GpuImage& operator=(const GpuImage&) = delete("an image has one owner");

    GpuImage(GpuImage&& other) noexcept;

    GpuImage& operator=(GpuImage&& other) noexcept;

#pragma region Getters

    // A number that no other image of the device has or had, 0 for an empty one. What is kept for an image is kept by it: the handle
    // of an image that was destroyed can be the handle of a new one.
    [[nodiscard]] uint64_t GetId() const;

    [[nodiscard]] VkImage GetHandle() const;

    [[nodiscard]] VkImageView GetView() const;

    [[nodiscard]] GpuFormat GetFormat() const;

    [[nodiscard]] uint32_t GetWidth() const;

    [[nodiscard]] uint32_t GetHeight() const;

    [[nodiscard]] uint32_t GetMipLevels() const;

    [[nodiscard]] bool IsDepth() const;

    [[nodiscard]] VkImageAspectFlags GetAspect() const;

    // Whether a shader can read it: the commands leave an image that is drawn on in a layout for it.
    [[nodiscard]] bool IsSampled() const;

    [[nodiscard]] bool IsEmpty() const;

#pragma endregion

private:
    void _retire();

    GpuDevice* _device{nullptr};

    uint64_t _id{0};

    VkImage _image{};

    VkImageView _view{};

    VmaAllocation_T* _allocation{nullptr};

    GpuFormat _format{GpuFormat::RGBA8};

    uint32_t _width{0};

    uint32_t _height{0};

    uint32_t _mipLevels{1};

    bool _isSampled{false};
};
