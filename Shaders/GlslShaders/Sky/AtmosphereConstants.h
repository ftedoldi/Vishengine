#ifndef VE_ATMOSPHERE_CONSTANTS_H
#define VE_ATMOSPHERE_CONSTANTS_H

#include "../Common/CppWords.h"

#ifdef __cplusplus
/**
 * \brief The air of the Earth, and the sizes of its tables: the same constants for the shaders and for C++. In kilometers, and
 *  for each kilometer. From S. Hillaire, see "The sky" in Docs/Rendering.md.
 */
namespace VE::Atmosphere {
#endif

/**
 * \brief How far the ground is from the center of the planet.
 */
constexpr float GroundRadius = 6360.0f;

/**
 * \brief How far the end of the air is from the center of the planet.
 */
constexpr float TopRadius = 6460.0f;

/**
 * \brief How much of the light the molecules of the air scatter at the height of the ground: more of the blue.
 */
constexpr float RayleighRed = 5.802e-3f;
constexpr float RayleighGreen = 13.558e-3f;
constexpr float RayleighBlue = 33.1e-3f;

/**
 * \brief The height at which there are about a third of the molecules: 1 / e.
 */
constexpr float RayleighHeight = 8.0f;

/**
 * \brief How much of the light the dust scatters at the height of the ground on a clear day.
 */
constexpr float MieScattering = 3.996e-3f;

/**
 * \brief How much of the light the dust absorbs there.
 */
constexpr float MieAbsorption = 4.4e-3f;

/**
 * \brief The height at which there is about a third of the dust: 1 / e.
 */
constexpr float MieHeight = 1.2f;

/**
 * \brief How much of the light that the dust scatters goes on nearly straight: from 0, the same everywhere, to 1.
 */
constexpr float MieAsymmetry = 0.8f;

/**
 * \brief How much of the light the ozone absorbs where there is the most of it.
 */
constexpr float OzoneRed = 0.650e-3f;
constexpr float OzoneGreen = 1.881e-3f;
constexpr float OzoneBlue = 0.085e-3f;

/**
 * \brief The height at which there is the most ozone.
 */
constexpr float OzoneHeight = 25.0f;

/**
 * \brief How far from that height the ozone ends, above and below.
 */
constexpr float OzoneHalfWidth = 15.0f;

/**
 * \brief The height that the sky is seen from: the scenes are much smaller than the air.
 */
constexpr float ViewerHeight = 0.05f;

/**
 * \brief How large the disk of the sun is as it is seen from the Earth: the angle from its center to its border, in radians.
 */
constexpr float SunAngularRadius = 0.00465f;

/**
 * \brief How many triangles the disk of the sun is made of.
 */
constexpr int SunSliceCount = 32;

/**
 * \brief The size of the table of what is left of the light, for a height and a direction.
 */
constexpr uint32_t TransmittanceWidth = 256;
constexpr uint32_t TransmittanceHeight = 64;

/**
 * \brief The size of the table of the light that was scattered more than once, for a height and a place of the sun.
 */
constexpr uint32_t MultipleScatteringWidth = 64;
constexpr uint32_t MultipleScatteringHeight = 32;

/**
 * \brief The size of the table of the light that comes from each direction of the sky.
 */
constexpr uint32_t SkyViewWidth = 192;
constexpr uint32_t SkyViewHeight = 128;

#ifdef __cplusplus
}
#endif

#endif
