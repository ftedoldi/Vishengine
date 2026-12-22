#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/VulkanMemory.h"

#include <cstddef>
#include <span>

/// @brief Memory that the GPU copies to and the CPU reads: where what is read back arrives. It only grows.
class GpuHostBuffer {
public:
    explicit GpuHostBuffer(GpuDevice& device);

    ~GpuHostBuffer();

    GpuHostBuffer(const GpuHostBuffer&) = delete("owns memory of the GPU");

    GpuHostBuffer& operator=(const GpuHostBuffer&) = delete("owns memory of the GPU");

    GpuHostBuffer(GpuHostBuffer&&) = delete("owns memory of the GPU");

    GpuHostBuffer& operator=(GpuHostBuffer&&) = delete("owns memory of the GPU");

    /// @brief Makes it at least as large as bytes. When it grows, what it held is lost.
    void Reserve(std::size_t bytes);

    /// @brief Copies its first bytes out.
    /// @pre The GPU is done with the commands that wrote them.
    void Read(std::span<std::byte> bytes) const;

#pragma region Getters

    /// @brief Null until something is reserved.
    [[nodiscard]] VkBuffer GetHandle() const;

    [[nodiscard]] std::size_t GetBytes() const;

#pragma endregion

private:
    GpuDevice& _device;

    VE::Vulkan::AllocatedBuffer _storage{};
};
