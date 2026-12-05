#pragma once

#include <cstdint>

// Of the colliders, shared by them and the tests. See Docs/Physics.md.
namespace VE::Collider {

// The triangles that a leaf of a TriangleBvh has at the most.
constexpr uint32_t BvhLeafSize{4};

}
