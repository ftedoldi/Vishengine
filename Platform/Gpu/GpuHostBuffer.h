#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/VulkanMemory.h"

#include <cstddef>
#include <span>

/**
 * \brief Memory that the GPU copies to and the CPU reads: where what is read back arrives. It only grows.
 */
class GpuHostBuffer {
public:
    /**
     * \brief Makes the buffer without memory.
     * \param device The GPU device. It outlives the buffer.
     */
    explicit GpuHostBuffer(GpuDevice& device);

    ~GpuHostBuffer();

    GpuHostBuffer(const GpuHostBuffer&) = delete("owns memory of the GPU");

    GpuHostBuffer& operator=(const GpuHostBuffer&) = delete("owns memory of the GPU");

    GpuHostBuffer(GpuHostBuffer&&) = delete("owns memory of the GPU");

    GpuHostBuffer& operator=(GpuHostBuffer&&) = delete("owns memory of the GPU");

    /**
     * \brief Makes room for a number of bytes. When the buffer has to grow, what it held is lost.
     * \param bytes The least size of the buffer, in bytes.
     */
    void Reserve(std::size_t bytes);

    /**
     * \brief Copies the first bytes of the buffer out. The GPU must be done with the commands that wrote them.
     * \param bytes Filled with what is read: not more bytes than the buffer has.
     */
    void Read(std::span<std::byte> bytes) const;

#pragma region Getters

    /**
     * \brief Gives the Vulkan buffer.
     * \return The handle, null until something is reserved.
     */
    [[nodiscard]] VkBuffer GetHandle() const;

    /**
     * \brief Tells how large the buffer is.
     * \return The size of the buffer, in bytes.
     */
    [[nodiscard]] std::size_t GetBytes() const;

#pragma endregion

private:
    GpuDevice& _device;

    VE::Vulkan::AllocatedBuffer _storage{};
};
