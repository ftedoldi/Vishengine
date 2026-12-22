#pragma once

#include <vulkan/vulkan_core.h>

#include <cstddef>
#include <cstdint>
#include <ranges>
#include <span>
#include <type_traits>
#include <utility>

struct VmaAllocation_T;

class GpuDevice;

// What a buffer is used for. It can always be copied from and to.
enum class GpuBufferUsage : uint32_t {
    Storage = 1,
    Uniform = 2,
    Vertex = 4,
    Index = 8,
    Indirect = 16,
};

[[nodiscard]] constexpr GpuBufferUsage operator|(const GpuBufferUsage first, const GpuBufferUsage second) {
    return static_cast<GpuBufferUsage>(std::to_underlying(first) | std::to_underlying(second));
}

// A block of GPU memory that the shaders read and write, and the CPU only reaches with the commands of GpuCommands: a buffer object of
// OpenGL. It has no storage until it is given some, and what it holds is lost when it is given another.
class GpuBuffer {
public:
    GpuBuffer() = default;

    // Without storage: Reallocate() or SetData() give it some. As glCreateBuffers.
    GpuBuffer(GpuDevice& device, GpuBufferUsage usage);

    // With storage of bytes, which holds nothing known.
    GpuBuffer(GpuDevice& device, GpuBufferUsage usage, std::size_t bytes);

    ~GpuBuffer();

    GpuBuffer(const GpuBuffer&) = delete("a buffer has one owner");

    GpuBuffer& operator=(const GpuBuffer&) = delete("a buffer has one owner");

    GpuBuffer(GpuBuffer&& other) noexcept;

    // Frees the storage it held.
    GpuBuffer& operator=(GpuBuffer&& other) noexcept;

#pragma region Storage

    // New storage, in place of the one it has: the contents are lost.
    void Reallocate(std::size_t bytes);

    // The buffer holds bytes and is as large as them, as after glNamedBufferData. New storage only when the size changes.
    void SetData(std::span<const std::byte> bytes);

    // Elements: a vector, a span, an array.
    template<std::ranges::contiguous_range Elements>
        requires std::ranges::sized_range<Elements>
    void SetData(const Elements& elements);

#pragma endregion

    // Writes bytes at offset, in the order of the commands. const: it is the storage that stays, as for an image that is drawn on.
    void Update(std::size_t offset, std::span<const std::byte> bytes) const;

    // Writes elements from the element firstElement on.
    template<std::ranges::contiguous_range Elements>
        requires std::ranges::sized_range<Elements>
    void Update(std::size_t firstElement, const Elements& elements) const;

#pragma region Getters

    // A number that no other buffer of the device has, the same for as long as it lives: its storage and its handle can change.
    [[nodiscard]] uint64_t GetId() const;

    // Null when it has no storage.
    [[nodiscard]] VkBuffer GetHandle() const;

    [[nodiscard]] std::size_t GetBytes() const;

    [[nodiscard]] bool HasStorage() const;

#pragma endregion

private:
    // Retires the storage and unbinds it.
    void _free();

    // Retires the storage.
    void _retire();

    GpuDevice* _device{nullptr};

    uint64_t _id{0};

    GpuBufferUsage _usage{};

    VkBuffer _buffer{};

    VmaAllocation_T* _allocation{nullptr};

    std::size_t _bytes{0};
};

template<std::ranges::contiguous_range Elements>
    requires std::ranges::sized_range<Elements>
void GpuBuffer::SetData(const Elements& elements) {
    using Element = std::ranges::range_value_t<Elements>;
    static_assert(std::is_trivially_copyable_v<Element>);
    SetData(std::as_bytes(std::span<const Element>{std::ranges::data(elements), std::ranges::size(elements)}));
}

template<std::ranges::contiguous_range Elements>
    requires std::ranges::sized_range<Elements>
void GpuBuffer::Update(const std::size_t firstElement, const Elements& elements) const {
    using Element = std::ranges::range_value_t<Elements>;
    static_assert(std::is_trivially_copyable_v<Element>);
    Update(firstElement * sizeof(Element), std::as_bytes(std::span<const Element>{std::ranges::data(elements), std::ranges::size(elements)}));
}
