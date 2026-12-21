#pragma once

#include <vulkan/vulkan_core.h>

#include <cstddef>
#include <span>

struct VmaAllocation_T;

class GpuDevice;

// Memory that the GPU copies to and the CPU reads: where what is read back from the GPU arrives. The CPU cannot read the memory of
// the GPU where it is. It only grows.
class GpuHostBuffer {
public:
    explicit GpuHostBuffer(GpuDevice& device);

    ~GpuHostBuffer();

    GpuHostBuffer(const GpuHostBuffer&) = delete("owns memory of the GPU");

    GpuHostBuffer& operator=(const GpuHostBuffer&) = delete("owns memory of the GPU");

    GpuHostBuffer(GpuHostBuffer&&) = delete("owns memory of the GPU");

    GpuHostBuffer& operator=(GpuHostBuffer&&) = delete("owns memory of the GPU");

    // At least bytes large after it. When it grows, what it held is lost.
    void Reserve(std::size_t bytes);

    // Copies its first bytes out. The GPU must be done with the commands that wrote them.
    void Read(std::span<std::byte> bytes) const;

#pragma region Getters

    // Null until something is reserved.
    [[nodiscard]] VkBuffer GetHandle() const;

    [[nodiscard]] std::size_t GetBytes() const;

#pragma endregion

private:
    void _retire();

    GpuDevice& _device;

    VkBuffer _buffer{};

    VmaAllocation_T* _allocation{nullptr};

    std::byte* _mapped{nullptr};

    std::size_t _bytes{0};
};
