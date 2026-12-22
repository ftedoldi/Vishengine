#pragma once

#include <cstdint>

/**
 * \brief What is kept of each particle on the GPU to find what it touches: the same constants for the shaders and for
 *  C++.
 */
namespace VE::GpuParticle {

/**
 * \brief The end of a list of particles.
 */
constexpr uint32_t NoParticle{0xFFFFFFFF};

/**
 * \brief How many numbers are kept for each particle.
 */
constexpr uint32_t LinksPerParticle{8};

/**
 * \brief Set in the group of a particle that has something to touch in the current step.
 */
constexpr uint32_t SearchesBit{0x80000000};

}
