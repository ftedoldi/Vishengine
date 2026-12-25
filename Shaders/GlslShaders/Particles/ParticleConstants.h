#ifndef VE_PARTICLE_CONSTANTS_H
#define VE_PARTICLE_CONSTANTS_H

#include "../Common/CppWords.h"

#ifdef __cplusplus

/**
 * \brief What both solvers agree on about how the particles move and touch: the same constants for the shaders and for
 *  C++. See Docs/Physics.md.
 */
namespace VE::Particle {
#endif

/**
 * \brief Two particles closer than this, in meters, have no direction to be pushed apart along.
 */
constexpr float SamePlaceDistance = 1e-9f;

/**
 * \brief The depenetration from an old overlap may add to the speed of a particle no more than the gravity gives in these
 *  many substeps.
 */
constexpr float DepenetrationSubsteps = 16.f;

/**
 * \brief Impacts slower than what the gravity adds in these many substeps do not bounce.
 */
constexpr float RestitutionThresholdSubsteps = 2.f;

/**
 * \brief Two particles of an object kept out of itself are next to each other when they are no further than this at
 *  rest, in units of ParticleCollision::SelfDistance.
 */
constexpr float NextToEachOther = 1.001f;

/**
 * \brief How far a particle of an object kept out of itself goes in a substep, as a share of its
 *  ParticleCollision::SelfDistance. Only what links it or pushes it takes it further.
 */
constexpr float SelfTravelShare = 0.2f;

#ifdef __cplusplus
}
#endif

#endif
