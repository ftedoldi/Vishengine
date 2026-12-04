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

void PrintTo(const vec2& v, std::ostream* os);

void PrintTo(const vec3& v, std::ostream* os);

void PrintTo(const vec4& v, std::ostream* os);

void PrintTo(const quat& q, std::ostream* os);

}

namespace GlmTesting {

// All the comparisons are written so that a NaN fails.

#pragma region Assertions

testing::AssertionResult Vec3Near(const char* aText, const char* bText, const char*,
                                  const glm::vec3& a, const glm::vec3& b, float tolerance);

// q and -q are the same rotation.
testing::AssertionResult RotationNear(const char* aText, const char* bText, const char*,
                                      const glm::quat& a, const glm::quat& b, float tolerance);

testing::AssertionResult Mat4Near(const char* aText, const char* bText, const char*,
                                  const glm::mat4& a, const glm::mat4& b, float tolerance);

#pragma endregion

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
