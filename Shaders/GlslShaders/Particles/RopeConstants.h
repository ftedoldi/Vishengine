#ifndef VE_ROPE_CONSTANTS_H
#define VE_ROPE_CONSTANTS_H

#include "../Common/CppWords.h"

#ifdef __cplusplus

#include <cstdint>

/**
 * \brief The shape of the tube that draws a rope: the same constants for the shaders and for C++. It is made of rings of
 *  vertices, one around each particle, and some more that round its ends.
 */
namespace VE::RopeTube {
#endif

/**
 * \brief How many sides the tube has. A ring has one vertex more: the first one again, for the texture to close.
 */
constexpr uint32_t Sides = 12u;

/**
 * \brief How many rings round each end. The first and the last one of the tube are its tips, where all their vertices
 *  are in the same place.
 */
constexpr uint32_t EndRings = 3u;

/**
 * \brief A tube is at least as thick as this, in meters from its middle: a rope without thickness is seen too.
 */
constexpr float LeastRadius = 0.004f;

#ifdef __cplusplus
}
#endif

#endif
