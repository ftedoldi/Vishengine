#pragma once

#include "Coordinates/Transform.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <gtest/gtest.h>

#include <cmath>
#include <ostream>

/**
 * \brief What GoogleTest prints of these types when an assertion fails.
 */
namespace glm {

/**
 * \brief Prints a vector for the message of an assertion.
 * \param v The vector to print.
 * \param os Where to print it.
 */
void PrintTo(const vec2& v, std::ostream* os);

/**
 * \brief Prints a vector for the message of an assertion.
 * \param v The vector to print.
 * \param os Where to print it.
 */
void PrintTo(const vec3& v, std::ostream* os);

/**
 * \brief Prints a vector for the message of an assertion.
 * \param v The vector to print.
 * \param os Where to print it.
 */
void PrintTo(const vec4& v, std::ostream* os);

/**
 * \brief Prints a rotation for the message of an assertion.
 * \param q The rotation to print.
 * \param os Where to print it.
 */
void PrintTo(const quat& q, std::ostream* os);

}

/**
 * \brief Comparisons with a tolerance, for the assertions below. A value that is not a number is never near another.
 */
namespace GlmTesting {

#pragma region Assertions

/**
 * \brief Tells whether two vectors are near each other, component by component.
 * \param aText The first expression, as it is written in the test.
 * \param bText The second expression, as it is written in the test.
 * \param a The first vector.
 * \param b The second vector.
 * \param tolerance How far apart two components may be.
 * \return Success, or a failure that shows the two vectors.
 */
testing::AssertionResult Vec3Near(const char* aText, const char* bText, const char*,
                                  const glm::vec3& a, const glm::vec3& b, float tolerance);

/**
 * \brief Tells whether two quaternions are nearly the same rotation. A quaternion and its opposite are the same one.
 * \param aText The first expression, as it is written in the test.
 * \param bText The second expression, as it is written in the test.
 * \param a The first rotation.
 * \param b The second rotation.
 * \param tolerance How far apart two components may be.
 * \return Success, or a failure that shows the two rotations.
 */
testing::AssertionResult RotationNear(const char* aText, const char* bText, const char*,
                                      const glm::quat& a, const glm::quat& b, float tolerance);

/**
 * \brief Tells whether two matrices are near each other, element by element.
 * \param aText The first expression, as it is written in the test.
 * \param bText The second expression, as it is written in the test.
 * \param a The first matrix.
 * \param b The second matrix.
 * \param tolerance How far apart two elements may be.
 * \return Success, or a failure that shows the two matrices.
 */
testing::AssertionResult Mat4Near(const char* aText, const char* bText, const char*,
                                  const glm::mat4& a, const glm::mat4& b, float tolerance);

#pragma endregion

}

/**
 * \brief Expects two vectors to be near each other, component by component.
 */
#define EXPECT_VEC3_NEAR(a, b, tolerance) EXPECT_PRED_FORMAT3(GlmTesting::Vec3Near, a, b, tolerance)

#define ASSERT_VEC3_NEAR(a, b, tolerance) ASSERT_PRED_FORMAT3(GlmTesting::Vec3Near, a, b, tolerance)

/**
 * \brief Expects two quaternions to be nearly the same rotation.
 */
#define EXPECT_ROTATION_NEAR(a, b, tolerance) EXPECT_PRED_FORMAT3(GlmTesting::RotationNear, a, b, tolerance)

/**
 * \brief Expects two matrices to be near each other, element by element.
 */
#define EXPECT_MAT4_NEAR(a, b, tolerance) EXPECT_PRED_FORMAT3(GlmTesting::Mat4Near, a, b, tolerance)

/**
 * \brief Expects two transforms to have nearly the same position, rotation and scale.
 */
#define EXPECT_TRANSFORM_NEAR(a, b, tolerance)                                     \
    do {                                                                           \
        const Transform transformA{a};                                             \
        const Transform transformB{b};                                             \
        EXPECT_VEC3_NEAR(transformA.Position, transformB.Position, tolerance);     \
        EXPECT_ROTATION_NEAR(transformA.Rotation, transformB.Rotation, tolerance); \
        EXPECT_NEAR(transformA.Scale, transformB.Scale, tolerance);                \
    } while (false)
