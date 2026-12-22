#pragma once

#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuHostBuffer.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <type_traits>

/**
 * \brief A read of a buffer that does not wait: what the buffer held when it was asked for is taken some frames later.
 */
class GpuReadRequest {
public:
    /**
     * \brief Makes a reader, with nothing pending.
     * \param device The GPU device. It outlives the reader.
     */
    explicit GpuReadRequest(GpuDevice& device);

    /**
     * \brief Asks for a part of a buffer, as the commands recorded until now leave it. Nothing must be pending.
     * \param buffer The buffer to read. It must have storage.
     * \param offset Where to read, in bytes from the beginning.
     * \param bytes How many bytes to read, at least one.
     */
    void Request(const GpuBuffer& buffer, std::size_t offset, std::size_t bytes);

    /**
     * \brief Tells whether a request was made and not taken yet.
     * \return Whether a request is pending.
     */
    [[nodiscard]] bool IsPending() const;

    /**
     * \brief Tells whether what was requested can be taken without waiting for the GPU.
     * \return Whether it is there, false when nothing is pending.
     */
    [[nodiscard]] bool IsReady() const;

    /**
     * \brief Takes what was requested, and nothing is pending after. It waits for the GPU when it is not ready. A
     *  request must be pending.
     * \tparam Element The type of the elements, which are only bytes.
     * \tparam Extent How many elements the span has, when its type says it.
     * \param elements Filled with the first bytes of what was requested: not more than were asked for.
     */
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
