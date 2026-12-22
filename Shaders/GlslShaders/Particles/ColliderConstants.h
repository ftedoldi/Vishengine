#ifndef VE_COLLIDER_CONSTANTS_H
#define VE_COLLIDER_CONSTANTS_H

#include "../Common/CppWords.h"

#ifdef __cplusplus
#include <cstdint>

/**
 * \brief What both solvers agree on about the colliders: the same constants for the shaders and for C++. See
 *  Docs/Physics.md.
 */
namespace VE::Collider {
#endif

/**
 * \brief How many triangles a leaf of a TriangleBvh has at the most.
 */
constexpr uint32_t BvhLeafSize = 4;

/**
 * \brief How many nodes of a TriangleBvh wait to be searched at the most: a tree of 2^32 leaves split in halves. The
 *  deeper nodes are not searched.
 */
constexpr uint32_t BvhStackSize = 32;

/**
 * \brief How many vec4 a plane takes in the buffer of the colliders.
 */
constexpr uint32_t PlaneSize = 2;

/**
 * \brief How many vec4 a solid takes in the buffer of the colliders.
 */
constexpr uint32_t SolidSize = 5;

/**
 * \brief The number of a SolidSphere in SolidShape.
 */
constexpr uint32_t SphereKind = 0;

/**
 * \brief The number of a SolidBox in SolidShape.
 */
constexpr uint32_t BoxKind = 1;

/**
 * \brief The number of a SolidCapsule in SolidShape.
 */
constexpr uint32_t CapsuleKind = 2;

/**
 * \brief The number of a SolidMesh in SolidShape.
 */
constexpr uint32_t MeshKind = 3;

#ifdef __cplusplus
}
#endif

#endif
