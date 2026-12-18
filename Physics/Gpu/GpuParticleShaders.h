#pragma once

#include <cstddef>
#include <cstdint>

class GpuCommands;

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

// Runs the compute shader in use on count elements, in groups of GroupSize. What it wrote is seen by the next command.
void Dispatch(GpuCommands& commands, uint32_t count);

}
