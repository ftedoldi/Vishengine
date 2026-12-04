#include "Geometry.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace Math {

#pragma region Distances

float FindDistanceToSegment(const glm::vec3 point, const glm::vec3 from, const glm::vec3 to) {
    return std::sqrt(FindSquaredDistanceToSegment(point, from, to - from));
}

float FindSquaredDistanceToSegment(const glm::vec3 point, const glm::vec3 start, const glm::vec3 motion) {
    const auto lengthSquared{glm::dot(motion, motion)};
    // The test against zero is exact: it only keeps a division by zero out. A segment that rounding left almost a point gives its own
    // closest point all the same, and a share that a tiny length made huge (or infinite) is clamped back onto the segment.
    // Where the point is behind the start the share is clamped to 0, and the two ways meet there with the same distance: rounding on
    // either side of it gives the same answer.
    const auto share{lengthSquared > 0.f ? std::clamp(glm::dot(point - start, motion) / lengthSquared, 0.f, 1.f) : 0.f};
    const auto away{start + motion * share - point};
    return glm::dot(away, away);
}

// Ericson, Real-Time Collision Detection, 5.1.9 (ClosestPtSegmentSegment). His tests against zero are exact here as in his parallel
// case: they only keep a division by zero out, and at zero both answers are good. A segment that rounding left almost a point and is
// taken as a segment gives its own closest point, one that is taken as a point is wrong by its length, which is almost nothing.
float FindDistanceBetweenSegments(const glm::vec3 startA, const glm::vec3 motionA, const glm::vec3 startB, const glm::vec3 motionB) {
    const auto between{startA - startB};
    const auto lengthSquaredA{glm::dot(motionA, motionA)};
    const auto lengthSquaredB{glm::dot(motionB, motionB)};
    const auto alongA{glm::dot(motionA, between)};
    const auto alongB{glm::dot(motionB, between)};
    // Where the closest points are, from 0 at the start of each segment to 1 at its end.
    auto partA{0.f};
    auto partB{0.f};
    if (lengthSquaredA == 0.f && lengthSquaredB == 0.f) {
        return glm::length(between);
    }
    if (lengthSquaredA == 0.f) {
        partB = std::clamp(alongB / lengthSquaredB, 0.f, 1.f);
    } else if (lengthSquaredB == 0.f) {
        partA = std::clamp(-alongA / lengthSquaredA, 0.f, 1.f);
    } else {
        // The closest points of the two lines, then of the segments: the one that is beyond an end goes back to it, and the other one
        // goes where it is closest to that end.
        const auto together{glm::dot(motionA, motionB)};
        const auto denominator{lengthSquaredA * lengthSquaredB - together * together};
        // Parallel: any point of the first will do, the second follows. The denominator is the two lengths squared times the sine of
        // the angle squared, and rounding takes it to zero below a sine of about 5e-4 (the square root of twice the epsilon of a float):
        // those are taken as parallel too, and the distance may be too large by the length of the first times that sine. An epsilon
        // here only makes it worse: one of 1e-6 on the sine squared takes them as parallel up to a sine of 1e-3.
        if (denominator > 0.f) {
            partA = std::clamp((together * alongB - alongA * lengthSquaredB) / denominator, 0.f, 1.f);
        }
        partB = (together * partA + alongB) / lengthSquaredB;
        if (partB < 0.f) {
            partB = 0.f;
            partA = std::clamp(-alongA / lengthSquaredA, 0.f, 1.f);
        } else if (partB > 1.f) {
            partB = 1.f;
            partA = std::clamp((together - alongA) / lengthSquaredA, 0.f, 1.f);
        }
    }
    return glm::length(between + motionA * partA - motionB * partB);
}

#pragma endregion

}
