#pragma once

#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuHostBuffer.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <type_traits>

/// @brief A read of a buffer that does not wait: what it held when it was asked for is taken some frames later.
class GpuReadRequest {
public:
    explicit GpuReadRequest(GpuDevice& device);

    /// @brief Asks for bytes of a buffer from offset, as the commands recorded until now leave them.
    /// @pre Nothing is pending.
    void Request(const GpuBuffer& buffer, std::size_t offset, std::size_t bytes);

    /// @brief Whether a request was made and not taken yet.
    [[nodiscard]] bool IsPending() const;

    /// @brief Whether Take() would not wait. False when nothing is pending.
    [[nodiscard]] bool IsReady() const;

    /// @brief Fills elements with the first bytes of what was requested. Nothing is pending after.
    /// @pre A request is pending.
    /// @note Waits for the GPU if IsReady() is false.
    template<typename Element, std::size_t Extent>
        requires std::is_trivially_copyable_v<Element>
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
    requires std::is_trivially_copyable_v<Element>
void GpuReadRequest::Take(const std::span<Element, Extent> elements) {
    _takeBytes(std::as_writable_bytes(elements));
}
