#pragma once

#include "Platform/Gpu/GpuHostBuffer.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <type_traits>

class GpuBuffer;
class GpuDevice;

// A read of a buffer that does not wait: the GPU copies bytes of it where the CPU reads them, and the CPU takes them when the GPU has
// got there, frames later. The copy is what the buffer held when it was asked. OpenGL: a fence and glGetNamedBufferSubData.
class GpuReadRequest {
public:
    explicit GpuReadRequest(GpuDevice& device);

    // Asks for bytes of a buffer from offset, to be taken later: the copy is recorded after what was asked until now. One at a time.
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

    // Where the copy is made.
    GpuHostBuffer _host;

    std::size_t _requestedBytes{0};

    // The serial of the commands that copy. None when nothing is pending.
    std::optional<uint64_t> _serial{};
};

template<typename Element, std::size_t Extent>
void GpuReadRequest::Take(const std::span<Element, Extent> elements) {
    static_assert(std::is_trivially_copyable_v<Element>);
    _takeBytes(std::as_writable_bytes(elements));
}
