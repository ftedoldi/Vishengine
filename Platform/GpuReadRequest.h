#pragma once

#include <vulkan/vulkan_core.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <type_traits>

struct VmaAllocation_T;

class GpuBuffer;
class GpuDevice;

// A read of a buffer that does not wait: the GPU copies bytes of it where the CPU can read them, and the CPU takes them when the GPU has got
// there, frames later. The copy is what the buffer held at the time of the request. In Vulkan the CPU cannot read the memory of the GPU where
// it is: it has to be copied, and the CPU has to know that the GPU has done it. OpenGL: GpuReadback in the past, with glGetNamedBufferSubData.
class GpuReadRequest {
public:
    explicit GpuReadRequest(GpuDevice& device);

    ~GpuReadRequest();

    GpuReadRequest(const GpuReadRequest&) = delete("owns the memory that the copy is made to");

    GpuReadRequest& operator=(const GpuReadRequest&) = delete("owns the memory that the copy is made to");

    GpuReadRequest(GpuReadRequest&&) = delete("owns the memory that the copy is made to");

    GpuReadRequest& operator=(GpuReadRequest&&) = delete("owns the memory that the copy is made to");

    // Asks for bytes of a buffer from offset, to be taken later: the copy is recorded after what was asked until now. Only one request at a
    // time: none must be pending.
    void Request(const GpuBuffer& buffer, std::size_t offset, std::size_t bytes);

    // Whether a request was made and not taken yet.
    [[nodiscard]] bool IsPending() const;

    // Asks without waiting whether the GPU has made the copy of the request. False when none is pending.
    [[nodiscard]] bool IsReady() const;

    // Fills elements with the first bytes of what was requested. Waits if it is not ready: ask IsReady() first not to. Nothing is pending after.
    template<typename Element, std::size_t Extent>
    void Take(std::span<Element, Extent> elements);

private:
    void _takeBytes(std::span<std::byte> bytes);

    GpuDevice& _device;

    VkBuffer _buffer{};

    VmaAllocation_T* _allocation{nullptr};

    std::byte* _mapped{nullptr};

    std::size_t _capacity{0};

    std::size_t _requestedBytes{0};

    // The serial of the commands that copy. None when nothing is pending.
    std::optional<uint64_t> _serial{};
};

template<typename Element, std::size_t Extent>
void GpuReadRequest::Take(const std::span<Element, Extent> elements) {
    static_assert(std::is_trivially_copyable_v<Element>);
    _takeBytes(std::as_writable_bytes(elements));
}
