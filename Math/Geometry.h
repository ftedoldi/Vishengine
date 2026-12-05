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

#pragma endregion

}
