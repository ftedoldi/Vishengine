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
 * \brief How many numbers the contact data of each particle has. The constants that end with Offset say where each is
 *  among them.
 */
constexpr uint32_t ContactDataSize = 8;

/**
 * \brief The group of the particle in GroupMask, 0 when it collides with everything, and CandidateBit.
 */
constexpr uint32_t GroupOffset = 0;

/**
 * \brief The bits of GroupOffset that are the group.
 */
constexpr uint32_t GroupMask = 0x7FFFFFFFu;

/**
 * \brief The bit of GroupOffset of a particle that has something to touch in the current step.
 */
constexpr uint32_t CandidateBit = 0x80000000u;

/**
 * \brief The next particle of the same slot of the grid, or NoParticle.
 */
constexpr uint32_t NextInSlotOffset = 1;

/**
 * \brief The first of two: what the pushes on the particle were divided by in the last two substeps, as the bits of a
 *  float. 0 when it touched none.
 */
constexpr uint32_t AveragingDivisorOffset = 2;

/**
 * \brief The first of three: where the particle is at rest in its object, as the bits of three floats.
 */
constexpr uint32_t RestPositionOffset = 4;

/**
 * \brief The ParticleCollision::SelfDistance of the particle, as the bits of a float.
 */
constexpr uint32_t SelfDistanceOffset = 7;

/**
 * \brief How many of the particles that a particle touched in a substep are listed. The others are looked for again.
 */
constexpr uint32_t MaxListedTouches = 16;

#ifdef __cplusplus
}
#endif

#endif
