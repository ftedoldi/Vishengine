#pragma once

#include <cstdint>

/**
 * \brief What the colliders and their tests agree on. See Docs/Physics.md.
 */
namespace VE::Collider {

/**
 * \brief How many triangles a leaf of a TriangleBvh has at the most.
 */
constexpr uint32_t BvhLeafSize{4};

}
