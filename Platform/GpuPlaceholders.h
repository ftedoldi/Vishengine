#pragma once

#include <vulkan/vulkan_core.h>

struct VmaAllocation_T;

class GpuDevice;
class GpuImageLayouts;

// The image that a sampler number holds while nothing is bound to it.
struct GpuPlaceholderImage {
    VkImage Image{};
    VkImageView View{};
    VkSampler Sampler{};
    VkImageAspectFlags Aspect{};
};

// What the numbers of the shaders hold while nothing is bound to them: Vulkan wants a resource at every number that a shader reads,
// where OpenGL read zeros. A buffer of zeros, a white texel, and a far depth.
class GpuPlaceholders {
public:
    explicit GpuPlaceholders(GpuDevice& device);

    ~GpuPlaceholders();

    GpuPlaceholders(const GpuPlaceholders&) = delete("owns a buffer and images of the GPU");

    GpuPlaceholders& operator=(const GpuPlaceholders&) = delete("owns a buffer and images of the GPU");

    GpuPlaceholders(GpuPlaceholders&&) = delete("owns a buffer and images of the GPU");

    GpuPlaceholders& operator=(GpuPlaceholders&&) = delete("owns a buffer and images of the GPU");

    // Records the commands that fill them, and leaves the images as the shaders read them. Once, in the first command buffer: the
    // commands that it needs do not exist when this is made.
    void Fill(VkCommandBuffer commandBuffer, GpuImageLayouts& layouts);

#pragma region Getters

    [[nodiscard]] bool IsFilled() const;

    // Zeros, as large as any block of a shader.
    [[nodiscard]] VkBuffer GetBuffer() const;

    // For a sampler of colors, or for one of depths.
    [[nodiscard]] const GpuPlaceholderImage& GetImage(bool isDepth) const;

#pragma endregion

private:
    GpuDevice& _device;

    VkBuffer _buffer{};

    VmaAllocation_T* _bufferAllocation{};

    GpuPlaceholderImage _color{};

    VmaAllocation_T* _colorAllocation{};

    GpuPlaceholderImage _depth{};

    VmaAllocation_T* _depthAllocation{};

    bool _isFilled{false};
};
