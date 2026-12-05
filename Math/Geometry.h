#pragma once

#include <glm/vec3.hpp>

namespace Math {

#pragma region Distances

// How far from a segment a point is.
[[nodiscard]] float FindDistanceToSegment(glm::vec3 point, glm::vec3 from, glm::vec3 to);

// The same, squared, of the segment from start along motion: no square root, for what compares it with a squared distance in a hot loop.
[[nodiscard]] float FindSquaredDistanceToSegment(glm::vec3 point, glm::vec3 start, glm::vec3 motion);

// The closest that two points get, each anywhere on its segment: from its start, along its motion. Each point on its own, not at the
// same time: of two paths, not of two things that go along them together. Two segments whose angle has a sine below about 5e-4 are
// taken as parallel, and their distance may be too large by the length of the first times that sine: 0.5 mm for a meter.
[[nodiscard]] float FindDistanceBetweenSegments(glm::vec3 startA, glm::vec3 motionA, glm::vec3 startB, glm::vec3 motionB);

// How far from the box between lower and upper a point is, squared: 0 inside it. The same as SquaredDistanceToBox() of
// ParticleColliders.glsl.
[[nodiscard]] float FindSquaredDistanceToBox(glm::vec3 point, glm::vec3 lower, glm::vec3 upper);

#pragma endregion

#pragma region Closest points

// The point of triangle abc that is the nearest to point: in the region of one of its corners, of one of its sides, or inside it
// (Ericson, "Real-Time Collision Detection", 5.1.5). The same steps as ClosestPointOnTriangle() of ParticleColliders.glsl.
[[nodiscard]] glm::vec3 FindClosestPointOnTriangle(glm::vec3 point, glm::vec3 a, glm::vec3 b, glm::vec3 c);

#pragma endregion

}
