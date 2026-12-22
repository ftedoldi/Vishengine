#pragma once

#include <cstdint>

/// @brief What the parts of the GpuParticleSolver and the Particle*.glsl shaders agree on, as in ParticleCells.glsl.
namespace VE::GpuParticle {

/// @brief The end of a list of particles.
constexpr uint32_t NoParticle{0xFFFFFFFF};

/// @brief The numbers that the grid keeps for each particle.
constexpr uint32_t LinksPerParticle{8};

/// @brief In the group of a particle that has something to touch in this step.
constexpr uint32_t SearchesBit{0x80000000};

}
