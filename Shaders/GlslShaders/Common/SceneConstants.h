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
 * \brief The culling of a view that is done once: by the frustum alone.
 */
constexpr uint32_t SinglePhase = 0u;

/**
 * \brief The first of two: what was visible in the last frame, and is in the frustum.
 */
constexpr uint32_t EarlyPhase = 1u;

/**
 * \brief The second of two: everything in the frustum that the depths of the first do not hide.
 */
constexpr uint32_t LatePhase = 2u;

/**
 * \brief How many directional lights shine at the most. The one that casts the shadows always does; which of the others
 *  are left out is not said.
 */
constexpr uint32_t MaxDirectionalLights = 4;

/**
 * \brief How many point lights shine at the most. Which ones are left out is not said.
 */
constexpr uint32_t MaxPointLights = 16;

/**
 * \brief In how many parts the view of the camera is divided for the shadows, from near to far. Each has its own map.
 */
constexpr uint32_t ShadowCascadeCount = 4;

/**
 * \brief The width and the height of the shadow map of each part, in texels.
 */
constexpr uint32_t ShadowMapSize = 2048;

/**
 * \brief The part of a shadow map, from its border, where its shadows pass to the ones of the next map: from 0 to 1,
 *  of half its size.
 */
constexpr float ShadowFade = 0.1f;

/**
 * \brief How many samples each texel has where the scene is drawn: the edges have as many steps between one side and the
 *  other.
 */
constexpr uint32_t SampleCount = 4;

/**
 * \brief The texels of a masked material with less alpha than this are cut out: nothing is drawn there.
 */
constexpr float AlphaCutoff = 0.1f;

#ifdef __cplusplus
}
#endif

#endif
