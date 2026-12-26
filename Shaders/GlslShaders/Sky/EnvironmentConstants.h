#ifndef VE_ENVIRONMENT_CONSTANTS_H
#define VE_ENVIRONMENT_CONSTANTS_H

#include "../Common/CppWords.h"

#ifdef __cplusplus
/**
 * \brief The sizes of what is known of the light from each direction: the same constants for the shaders and for C++. See
 *  "The sky" in Docs/Rendering.md.
 */
namespace VE::Environment {
#endif

/**
 * \brief The side of the environment map, in texels.
 */
constexpr uint32_t MapSize = 64;

/**
 * \brief How many coefficients the ambient light has: the spherical harmonics up to the second degree.
 */
constexpr uint32_t CoefficientCount = 9;

#ifdef __cplusplus
}
#endif

#endif
