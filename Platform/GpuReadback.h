#pragma once

#include "Platform/GlBuffer.h"
#include "Platform/GlFence.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <type_traits>

// How the CPU reads what the GPU holds: every read of the engine goes through here. OpenGL lets the CPU read a buffer or a texture
// where it is, and waits for the GPU by itself. Vulkan does not: after a barrier the GPU copies the data into memory that the CPU can
// read, and the CPU waits for a fence before it looks at that memory. So there are two kinds of read. One that waits (the static
// functions) is for what is not asked every frame. One that does not wait (Request, IsReady, Take) gives the data some frames later,
// when the GPU has got there. See "Phase 0.5" in Docs/Vulkan.md.
// It needs an OpenGL 4.6 context from when it is first used to when it is destroyed.
class GpuReadback {
public:
    // The texels that the engine reads.
    enum class TexelFormat {
        // 32 bits, as the uint of GLSL.
        UnsignedInteger,
        // 32 bits, a float.
        Depth,
    };

#pragma region Reads that wait

    // Waits for the GPU to finish what writes the buffer, and fills elements with the ones from firstElement on.
    template<typename Element, std::size_t Extent>
    static void ReadBuffer(const GlBuffer& buffer, std::size_t firstElement, std::span<Element, Extent> elements);

    // The texel at the first column of the first row of the first level of a texture. Waits for the GPU to finish drawing it.
    template<typename Texel>
    [[nodiscard]] static Texel ReadTexel(uint32_t texture, TexelFormat format);

#pragma endregion

#pragma region A read that does not wait

    // Asks for bytes of a buffer from offset, to be taken later: the GPU copies them where the CPU can read them, after what it was
    // asked until now. Only one request at a time: none must be pending.
    void Request(const GlBuffer& buffer, std::size_t offset, std::size_t bytes);

    // Whether a request was made and not taken yet.
    [[nodiscard]] bool IsPending() const;

    // Asks without waiting whether the GPU has made the copy of the request. False when none is pending.
    [[nodiscard]] bool IsReady() const;

    // Fills elements with the first bytes of what was requested, as they were when the GPU got to the request. Waits if it is not
    // ready: ask IsReady() first not to. Nothing is pending after.
    template<typename Element, std::size_t Extent>
    void Take(std::span<Element, Extent> elements);

#pragma endregion

private:
    static void _readBytes(const GlBuffer& buffer, std::size_t offset, std::span<std::byte> bytes);

    static void _readTexel(uint32_t texture, TexelFormat format, std::span<std::byte> texel);

    void _takeBytes(std::span<std::byte> bytes);

    // Where the GPU copies what is requested. Made by the first request, as most do not make one.
    GlBuffer _staging{};

    // Signalled when the copy of the request is made. None when none is pending.
    std::optional<GlFence> _fence{};

    std::size_t _requestedBytes{0};
};

template<typename Element, std::size_t Extent>
void GpuReadback::ReadBuffer(const GlBuffer& buffer, const std::size_t firstElement, const std::span<Element, Extent> elements) {
    static_assert(std::is_trivially_copyable_v<Element>);
    _readBytes(buffer, firstElement * sizeof(Element), std::as_writable_bytes(elements));
}

template<typename Texel>
Texel GpuReadback::ReadTexel(const uint32_t texture, const TexelFormat format) {
    static_assert(std::is_trivially_copyable_v<Texel>);
    Texel texel{};
    _readTexel(texture, format, std::as_writable_bytes(std::span{&texel, 1}));
    return texel;
}

template<typename Element, std::size_t Extent>
void GpuReadback::Take(const std::span<Element, Extent> elements) {
    static_assert(std::is_trivially_copyable_v<Element>);
    _takeBytes(std::as_writable_bytes(elements));
}
