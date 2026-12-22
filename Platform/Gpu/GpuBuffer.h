#pragma once

#include "Platform/EnumFlags.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/VulkanMemory.h"

#include <cstddef>
#include <cstdint>
#include <ranges>
#include <span>
#include <type_traits>

/// @brief What a buffer is used for. It can always be copied from and to.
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

/// @brief What is copied to a buffer or from it: a vector, a span, an array, of elements that are only bytes.
template<typename Range>
concept Elements = std::ranges::contiguous_range<Range> && std::ranges::sized_range<Range> && std::is_trivially_copyable_v<std::ranges::range_value_t<Range>>;

}

/// @brief A block of memory of the GPU, that the CPU only reaches with commands. It has no storage until it is given some.
class GpuBuffer {
public:
    GpuBuffer() = default;

    /// @brief A buffer without storage.
    GpuBuffer(GpuDevice& device, GpuBufferUsage usage);

    /// @brief A buffer with storage, which holds nothing known.
    GpuBuffer(GpuDevice& device, GpuBufferUsage usage, std::size_t bytes);

    ~GpuBuffer();

    GpuBuffer(const GpuBuffer&) = delete("a buffer has one owner");

    GpuBuffer& operator=(const GpuBuffer&) = delete("a buffer has one owner");

    GpuBuffer(GpuBuffer&& other) noexcept;

    GpuBuffer& operator=(GpuBuffer&& other) noexcept;

#pragma region Storage

    /// @brief Gives it new storage: what it held is lost, and what is bound to it stays bound.
    void Reallocate(std::size_t bytes);

    /// @brief Makes it at least as large as bytes. When it has to grow it grows to twice its size at least, and what it held is lost.
    void Reserve(std::size_t bytes);

    /// @brief Makes it as large as bytes, not less than it is, and keeps what it held. What is after that holds nothing known.
    void Grow(std::size_t bytes);

    /// @brief Makes it hold these bytes and be as large as them. With none it has no storage any more.
    void SetData(std::span<const std::byte> bytes);

    template<VE::Gpu::Elements Range>
    void SetData(const Range& elements);

#pragma endregion

#pragma region Contents

    /// @brief Writes bytes at offset, in the order of the commands.
    void Update(std::size_t offset, std::span<const std::byte> bytes) const;

    /// @brief Writes elements from the place of the element firstElement on.
    template<VE::Gpu::Elements Range>
    void Update(std::size_t firstElement, const Range& elements) const;

    /// @brief Fills elements with what it holds from the place of the element firstElement on.
    /// @note Waits for the GPU. GpuReadRequest does not.
    template<VE::Gpu::Elements Range>
    void Read(std::size_t firstElement, Range& elements) const;

#pragma endregion

#pragma region Getters

    /// @brief A number that no other buffer of the device has or had, the same also when it is given other storage or is moved.
    [[nodiscard]] uint64_t GetId() const;

    /// @brief Null when it has no storage.
    [[nodiscard]] VkBuffer GetHandle() const;

    [[nodiscard]] std::size_t GetBytes() const;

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
