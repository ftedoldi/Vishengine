#include "Geometry.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vector_relational.hpp>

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

// The same as SquaredDistanceToBox() of ParticleColliders.glsl.
float FindSquaredDistanceToBox(const glm::vec3 point, const glm::vec3 lower, const glm::vec3 upper) {
    const auto outside{glm::max(glm::max(lower - point, point - upper), 0.f)};
    return glm::dot(outside, outside);
}

#pragma endregion

#pragma region Closest points

// Ericson, Real-Time Collision Detection, 5.1.5: in the region of a corner, of a side, or inside. The same steps as
// ClosestPointOnTriangle() of ParticleColliders.glsl.
glm::vec3 FindClosestPointOnTriangle(const glm::vec3 point, const glm::vec3 a, const glm::vec3 b, const glm::vec3 c) {
    const auto ab{b - a};
    const auto ac{c - a};
    const auto ap{point - a};
    const auto d1{glm::dot(ab, ap)};
    const auto d2{glm::dot(ac, ap)};
    if (d1 <= 0.f && d2 <= 0.f) {
        return a;
    }
    const auto bp{point - b};
    const auto d3{glm::dot(ab, bp)};
    const auto d4{glm::dot(ac, bp)};
    if (d3 >= 0.f && d4 <= d3) {
        return b;
    }
    const auto vc{d1 * d4 - d3 * d2};
    if (vc <= 0.f && d1 >= 0.f && d3 <= 0.f) {
        return a + ab * (d1 / (d1 - d3));
    }
    const auto cp{point - c};
    const auto d5{glm::dot(ab, cp)};
    const auto d6{glm::dot(ac, cp)};
    if (d6 >= 0.f && d5 <= d6) {
        return c;
    }
    const auto vb{d5 * d2 - d1 * d6};
    if (vb <= 0.f && d2 >= 0.f && d6 <= 0.f) {
        return a + ac * (d2 / (d2 - d6));
    }
    const auto va{d3 * d6 - d5 * d4};
    if (va <= 0.f && d4 - d3 >= 0.f && d5 - d6 >= 0.f) {
        return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
    }
    const auto denominator{1.f / (va + vb + vc)};
    return a + ab * (vb * denominator) + ac * (vc * denominator);
}

#pragma endregion

glm::length_t FindLargestComponent(const glm::vec3 vector) {
    if (vector.x > vector.y) {
        return vector.x > vector.z ? 0 : 2;
    }
    return vector.y > vector.z ? 1 : 2;
}

glm::vec3 DivideOrZero(const glm::vec3 vector, const glm::vec3 divisor) {
    const auto isZero{glm::equal(divisor, glm::vec3{0.f})};
    return glm::mix(vector / glm::mix(divisor, glm::vec3{1.f}, isZero), glm::vec3{0.f}, isZero);
}

}
