#pragma once

#include "Coordinates/Transform.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <gtest/gtest.h>

#include <cmath>
#include <ostream>

// Printers used by GoogleTest when an assertion on these types fails.
namespace glm {

inline void PrintTo(const vec2& v, std::ostream* const os) { *os << "(" << v.x << ", " << v.y << ")"; }
inline void PrintTo(const vec3& v, std::ostream* const os) { *os << "(" << v.x << ", " << v.y << ", " << v.z << ")"; }
inline void PrintTo(const vec4& v, std::ostream* const os) { *os << "(" << v.x << ", " << v.y << ", " << v.z << ", " << v.w << ")"; }
inline void PrintTo(const quat& q, std::ostream* const os) { *os << "quat(" << q.x << ", " << q.y << ", " << q.z << ", w=" << q.w << ")"; }

}

namespace GlmTesting {

// All the comparisons are written so that a NaN fails.

inline testing::AssertionResult Vec3Near(const char* const aText, const char* const bText, const char*,
                                         const glm::vec3& a, const glm::vec3& b, const float tolerance) {
    for (int i{0}; i < 3; ++i) {
        if (!(std::abs(a[i] - b[i]) <= tolerance)) {
            return testing::AssertionFailure() << aText << " = " << testing::PrintToString(a) << "\n"
                                               << bText << " = " << testing::PrintToString(b) << "\n"
                                               << "differ by more than " << tolerance;
        }
    }
    return testing::AssertionSuccess();
}

// q and -q are the same rotation.
inline testing::AssertionResult RotationNear(const char* const aText, const char* const bText, const char*,
                                             const glm::quat& a, const glm::quat& b, const float tolerance) {
    if (!(std::abs(1.f - std::abs(glm::dot(a, b))) <= tolerance)) {
        return testing::AssertionFailure() << aText << " = " << testing::PrintToString(a) << "\n"
                                           << bText << " = " << testing::PrintToString(b) << "\n"
                                           << "are different rotations";
    }
    return testing::AssertionSuccess();
}

inline testing::AssertionResult Mat4Near(const char* const aText, const char* const bText, const char*,
                                         const glm::mat4& a, const glm::mat4& b, const float tolerance) {
    for (int column{0}; column < 4; ++column) {
        for (int row{0}; row < 4; ++row) {
            if (!(std::abs(a[column][row] - b[column][row]) <= tolerance)) {
                return testing::AssertionFailure() << aText << " and " << bText << " differ at column " << column << ", row " << row
                                                   << ": " << a[column][row] << " vs " << b[column][row];
            }
        }
    }
    return testing::AssertionSuccess();
}

}

#define EXPECT_VEC3_NEAR(a, b, tolerance) EXPECT_PRED_FORMAT3(GlmTesting::Vec3Near, a, b, tolerance)
#define EXPECT_ROTATION_NEAR(a, b, tolerance) EXPECT_PRED_FORMAT3(GlmTesting::RotationNear, a, b, tolerance)
#define EXPECT_MAT4_NEAR(a, b, tolerance) EXPECT_PRED_FORMAT3(GlmTesting::Mat4Near, a, b, tolerance)
#define EXPECT_TRANSFORM_NEAR(a, b, tolerance)                                     \
    do {                                                                           \
        const Transform transformA{a};                                             \
        const Transform transformB{b};                                             \
        EXPECT_VEC3_NEAR(transformA.Position, transformB.Position, tolerance);     \
        EXPECT_ROTATION_NEAR(transformA.Rotation, transformB.Rotation, tolerance); \
        EXPECT_NEAR(transformA.Scale, transformB.Scale, tolerance);                \
    } while (false)
