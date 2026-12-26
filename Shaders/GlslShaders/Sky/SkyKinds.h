#ifndef VE_SKY_KINDS_H
#define VE_SKY_KINDS_H

#include "../Common/CppWords.h"

#ifdef __cplusplus
/**
 * \brief The kinds of sky, as the shaders know them.
 */
namespace VE::SkyKinds {
#endif

constexpr uint32_t ColorSky = 0u;
constexpr uint32_t AtmosphereSky = 1u;

#ifdef __cplusplus
}
#endif

#endif
