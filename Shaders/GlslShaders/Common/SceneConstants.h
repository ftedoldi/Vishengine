#ifndef VE_SCENE_CONSTANTS_H
#define VE_SCENE_CONSTANTS_H

#include "CppWords.h"

#ifdef __cplusplus
#include <cstdint>

/**
 * \brief What the renderer and the shaders of the scene agree on: the same constants for the shaders and for C++.
 */
namespace VE::Scene {
#endif

/**
 * \brief The command of a drawable that has nothing to draw.
 */
constexpr uint32_t NoCommand = 0xFFFFFFFFu;

/**
 * \brief How many directional lights a lit pass has at the most. The others do not shine.
 */
constexpr uint32_t MaxDirectionalLights = 4;

/**
 * \brief How many point lights a lit pass has at the most. The others do not shine.
 */
constexpr uint32_t MaxPointLights = 16;

#ifdef __cplusplus
}
#endif

#endif
