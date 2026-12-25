#ifndef VE_DEPTH_RANGE_H
#define VE_DEPTH_RANGE_H

#include "CppWords.h"

#ifdef __cplusplus
/**
 * \brief Which way the depth goes: the same constants for the shaders and for C++. It is reversed, so that the floats that it
 *  is kept in tell apart what is far as well as what is near. See "Depth" in Docs/Rendering.md.
 */
namespace VE::DepthRange {
#endif

/**
 * \brief The depth of what is as near as a view can see.
 */
constexpr float NearestDepth = 1.0f;

/**
 * \brief The depth of what is as far as a view can see, and of where there is nothing.
 */
constexpr float FarthestDepth = 0.0f;

#ifdef __cplusplus
}
#endif

#endif
