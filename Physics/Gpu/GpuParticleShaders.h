#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

// What the parts of the GpuParticleSolver and the Particle*.glsl shaders agree on.
namespace VE::GpuParticle {

// As local_size_x in the shaders.
constexpr uint32_t GroupSize{64};

// Where the shaders find each buffer: Shaders/GlslShaders/Bindings.h.

// As in ParticleCells.glsl.
constexpr uint32_t NoParticle{0xFFFFFFFF};
constexpr uint32_t LinksPerParticle{8};
constexpr uint32_t SearchesBit{0x80000000};

// Of a buffer that holds nothing yet: it needs some storage to be bound.
constexpr std::ptrdiff_t PlaceholderBytes{32};

// Runs the compute shader in use on count elements, and makes what it wrote visible to the next one.
void Dispatch(uint32_t count);

// Replaces what a buffer holds.
void SendBytes(uint32_t buffer, std::span<const std::byte> bytes);

// The same, for the elements of a span.
template<typename Element>
void Send(const uint32_t buffer, const std::span<const Element> elements) {
    static_assert(std::is_trivially_copyable_v<Element>);
    SendBytes(buffer, std::as_bytes(elements));
}

}
