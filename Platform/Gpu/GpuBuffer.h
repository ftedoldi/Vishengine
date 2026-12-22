#pragma once

#include "Platform/EnumFlags.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/VulkanMemory.h"

#include <cstddef>
#include <cstdint>
#include <ranges>
#include <span>
#include <type_traits>

/**
 * \brief What a buffer is used for. Any buffer can also be copied from and to.
 */
enum class GpuBufferUsage : uint32_t {
    Storage = 1,
    Uniform = 2,
    Vertex = 4,
    Index = 8,
    Indirect = 16,
};

template<>
inline constexpr bool VE::IsFlags<GpuBufferUsage>{true};

namespace VE::Gpu {

/**
 * \brief What can be copied to a buffer or from it: elements one after the other, such as a vector, a span or an
 *  array, that are only bytes.
 * \tparam Range The type of the range of elements.
 */
template<typename Range>
concept Elements = std::ranges::contiguous_range<Range> && std::ranges::sized_range<Range> && std::is_trivially_copyable_v<std::ranges::range_value_t<Range>>;

}

/**
 * \brief A block of memory of the GPU. It has no storage until it is given some.
 */
class GpuBuffer {
public:
    GpuBuffer() = default;

    /**
     * \brief Makes a buffer without storage.
     * \param device The device that the buffer is of. It outlives the buffer.
     * \param usage What the buffer is used for.
     */
    GpuBuffer(GpuDevice& device, GpuBufferUsage usage);

    /**
     * \brief Makes a buffer with storage, whose contents are undefined.
     * \param device The device that the buffer is of. It outlives the buffer.
     * \param usage What the buffer is used for.
     * \param bytes The size of the storage, in bytes.
     */
    GpuBuffer(GpuDevice& device, GpuBufferUsage usage, std::size_t bytes);

    ~GpuBuffer();

    GpuBuffer(const GpuBuffer&) = delete("a buffer has one owner");

    GpuBuffer& operator=(const GpuBuffer&) = delete("a buffer has one owner");

    GpuBuffer(GpuBuffer&& other) noexcept;

    GpuBuffer& operator=(GpuBuffer&& other) noexcept;

#pragma region Storage

    /**
     * \brief Gives the buffer new storage. What it held is lost, and what is bound to it stays bound.
     * \param bytes The size of the new storage, in bytes.
     */
    void Reallocate(std::size_t bytes);

    /**
     * \brief Makes room for a number of bytes. When the buffer has to grow, what it held is lost.
     * \param bytes The least size of the storage, in bytes.
     */
    void Reserve(std::size_t bytes);

    /**
     * \brief Makes the buffer larger and keeps what it held. The contents of the new part are undefined.
     * \param bytes The new size of the storage, in bytes, not less than the current one.
     */
    void Grow(std::size_t bytes);

    /**
     * \brief Replaces what the buffer holds, and gives it the size of the new contents.
     * \param bytes The new contents. With none, the buffer has no storage any more.
     */
    void SetData(std::span<const std::byte> bytes);

    /**
     * \brief Replaces what the buffer holds, and gives it the size of the new contents.
     * \tparam Range The type of the range of elements.
     * \param elements The new contents. With none, the buffer has no storage any more.
     */
    template<VE::Gpu::Elements Range>
    void SetData(const Range& elements);

#pragma endregion

#pragma region Contents

    /**
     * \brief Writes a part of the buffer, in order with the other commands.
     * \param offset Where to write, in bytes from the beginning.
     * \param bytes What to write.
     */
    void Update(std::size_t offset, std::span<const std::byte> bytes) const;

    /**
     * \brief Writes a part of the buffer, in order with the other commands.
     * \tparam Range The type of the range of elements.
     * \param firstElement Where to write, in elements from the beginning.
     * \param elements What to write.
     */
    template<VE::Gpu::Elements Range>
    void Update(std::size_t firstElement, const Range& elements) const;

    /**
     * \brief Reads a part of the buffer. It waits for the GPU: a read request does not.
     * \tparam Range The type of the range of elements.
     * \param firstElement Where to read, in elements from the beginning.
     * \param elements Filled with what is read, as many elements as it has.
     */
    template<VE::Gpu::Elements Range>
    void Read(std::size_t firstElement, Range& elements) const;

#pragma endregion

#pragma region Getters

    /**
     * \brief Tells this buffer from every other of the device, also from the ones that were destroyed.
     * \return A number that stays the same when the buffer is moved or gets new storage.
     */
    [[nodiscard]] uint64_t GetId() const;

    /**
     * \brief Gives the Vulkan buffer.
     * \return The handle, null when the buffer has no storage.
     */
    [[nodiscard]] VkBuffer GetHandle() const;

    /**
     * \brief Tells how large the buffer is.
     * \return The size of the storage, in bytes.
     */
    [[nodiscard]] std::size_t GetBytes() const;

    /**
     * \brief Tells whether the buffer can hold anything.
     * \return Whether the buffer has storage.
     */
    [[nodiscard]] bool HasStorage() const;

#pragma endregion

private:
    // What is bound to it is bound to the new storage, and the old one stays until the commands that may use it are done.
    void _replaceStorage(VE::Vulkan::AllocatedBuffer storage);

    // Lets go of the storage, and nothing is bound to it any more.
    void _release();

    void _readBytes(std::size_t offset, std::span<std::byte> bytes) const;

    GpuDevice* _device{nullptr};

    uint64_t _id{0};

    GpuBufferUsage _usage{};

    VE::Vulkan::AllocatedBuffer _storage{};
};

template<VE::Gpu::Elements Range>
void GpuBuffer::SetData(const Range& elements) {
    SetData(std::as_bytes(std::span{std::ranges::cdata(elements), std::ranges::size(elements)}));
}

template<VE::Gpu::Elements Range>
void GpuBuffer::Update(const std::size_t firstElement, const Range& elements) const {
    Update(firstElement * sizeof(std::ranges::range_value_t<Range>),
           std::as_bytes(std::span{std::ranges::cdata(elements), std::ranges::size(elements)}));
}

template<VE::Gpu::Elements Range>
void GpuBuffer::Read(const std::size_t firstElement, Range& elements) const {
    _readBytes(firstElement * sizeof(std::ranges::range_value_t<Range>),
               std::as_writable_bytes(std::span{std::ranges::data(elements), std::ranges::size(elements)}));
}
