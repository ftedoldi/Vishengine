#ifndef VE_GPU_PARTICLE_CONSTANTS_H
#define VE_GPU_PARTICLE_CONSTANTS_H

#include "../Common/CppWords.h"

#ifdef __cplusplus
#include <cstdint>

/**
 * \brief What is kept of each particle on the GPU to find what it touches: the same constants for the shaders and for
 *  C++.
 */
namespace VE::GpuParticle {
#endif

/**
 * \brief The end of a list of particles.
 */
constexpr uint32_t NoParticle = 0xFFFFFFFFu;

/**
 * \brief How many numbers are kept for each particle: its links. The constants that begin with Link are their places.
 */
constexpr uint32_t LinksPerParticle = 8;

/**
 * \brief The group of the particle in GroupMask, 0 when it collides with everything, and SearchesBit.
 */
constexpr uint32_t LinkGroup = 0;

/**
 * \brief The bits of LinkGroup that are the group.
 */
constexpr uint32_t GroupMask = 0x7FFFFFFFu;

/**
 * \brief The bit of LinkGroup of a particle that has something to touch in the current step.
 */
constexpr uint32_t SearchesBit = 0x80000000u;

/**
 * \brief The next particle of the same slot of the grid, or NoParticle.
 */
constexpr uint32_t LinkNext = 1;

/**
 * \brief The first of two: how crowded the contacts of the particle were in the last two substeps, as the bits of a
 *  float. 0 when it touched none.
 */
constexpr uint32_t LinkCrowding = 2;

/**
 * \brief The first of three: where the particle is at rest in its object, as the bits of three floats.
 */
constexpr uint32_t LinkRest = 4;

/**
 * \brief The ParticleCollision::SelfDistance of the particle, as the bits of a float.
 */
constexpr uint32_t LinkSelfDistance = 7;

/**
 * \brief How many of the particles that a particle touched in a substep are listed. The others are looked for again.
 */
constexpr uint32_t MaxListedTouches = 16;

#ifdef __cplusplus
}
#endif

#endif
