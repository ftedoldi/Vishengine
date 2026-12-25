#include "Coordinates/DecomposedMatrix.h"
#include "Coordinates/Transform.h"
#include "Support/GlmTesting.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <gtest/gtest.h>

#include <array>

namespace {

const glm::mat4 Placed{Transform{{1.f, -2.f, 3.f}, glm::angleAxis(glm::radians(50.f), glm::normalize(glm::vec3{1.f, 2.f, -0.5f})), 0.7f}.ToMatrix()};

// The transform and the skew do together what the matrix does.
void ExpectSame(const DecomposedMatrix& decomposed, const glm::mat4& matrix) {
    for (const auto point : {glm::vec3{0.f}, glm::vec3{1.f, 0.f, 0.f}, glm::vec3{0.f, 1.f, 0.f}, glm::vec3{0.f, 0.f, 1.f}, glm::vec3{-2.f, 3.f, 0.5f}}) {
        EXPECT_VEC3_NEAR(decomposed.Transform.TransformPosition(decomposed.Skew * point), glm::vec3(matrix * glm::vec4(point, 1.f)), 1e-4f);
    }
    EXPECT_NEAR(glm::length(decomposed.Transform.Rotation), 1.f, 1e-5f);
    EXPECT_TRUE(glm::all(glm::greaterThanEqual(decomposed.Transform.Scale, glm::vec3{0.f})));
}

}

TEST(DecomposedMatrix, ATransformHasNoSkew) {
    const auto decomposed{DecomposedMatrix::FromMatrix(Placed)};
    EXPECT_EQ(decomposed.Skew, glm::mat3{1.f}) << "exactly";
    EXPECT_VEC3_NEAR(decomposed.Transform.Scale, glm::vec3(0.7f), 1e-5f);
    ExpectSame(decomposed, Placed);
}

TEST(DecomposedMatrix, ANonUniformScaleIsStillATransform) {
    const auto matrix{Placed * glm::scale(glm::mat4{1.f}, glm::vec3{1.f, 2.f, 3.f})};
    const auto decomposed{DecomposedMatrix::FromMatrix(matrix)};
    ExpectSame(decomposed, matrix);
    EXPECT_VEC3_NEAR(decomposed.Transform.Scale, glm::vec3(0.7f, 1.4f, 2.1f), 1e-5f);
    EXPECT_ROTATION_NEAR(decomposed.Transform.Rotation, DecomposedMatrix::FromMatrix(Placed).Transform.Rotation, 1e-4f);
    EXPECT_EQ(decomposed.Skew, glm::mat3{1.f}) << "exactly";
}

TEST(DecomposedMatrix, TheSkewCanBeAnything) {
    glm::mat4 shear{1.f};
    shear[1][0] = 0.8f;
    shear[2][1] = -0.3f;
    for (const auto& change : {// Turned under a non-uniform scale, and one along the axes.
                               glm::scale(glm::mat4{1.f}, glm::vec3{1.f, 4.f, 1.f}) * glm::rotate(glm::mat4{1.f}, 0.6f, glm::vec3{0.f, 0.f, 1.f}), shear,
                               // Reflections.
                               glm::scale(glm::mat4{1.f}, glm::vec3{-1.f, 1.f, 1.f}), glm::scale(glm::mat4{1.f}, glm::vec3{-1.f}),
                               glm::scale(glm::mat4{1.f}, glm::vec3{1.f, -2.f, 0.5f}),
                               // Flat, and a line.
                               glm::scale(glm::mat4{1.f}, glm::vec3{0.f, 1.f, 1.f}), glm::scale(glm::mat4{1.f}, glm::vec3{1.f, 0.f, 1.f}),
                               glm::scale(glm::mat4{1.f}, glm::vec3{1.f, 2.f, 0.f}), glm::scale(glm::mat4{1.f}, glm::vec3{0.f, 1.f, 0.f})}) {
        ExpectSame(DecomposedMatrix::FromMatrix(Placed * change), Placed * change);
    }
}

TEST(DecomposedMatrix, APointIsATransformWithoutSize) {
    const auto matrix{glm::translate(glm::mat4{1.f}, glm::vec3{1.f, 2.f, 3.f}) * glm::scale(glm::mat4{1.f}, glm::vec3{0.f})};
    const auto decomposed{DecomposedMatrix::FromMatrix(matrix)};
    EXPECT_EQ(decomposed.Transform.Scale, glm::vec3{0.f});
    ExpectSame(decomposed, matrix);
}

TEST(DecomposedMatrix, TwoSkewsAreTheSameButForRounding) {
    auto other{glm::mat3{1.f}};
    other[1][0] = 1e-5f;
    EXPECT_TRUE(AreSameSkew(glm::mat3{1.f}, other));
    other[1][0] = 1e-3f;
    EXPECT_FALSE(AreSameSkew(glm::mat3{1.f}, other));
}

TEST(DecomposedMatrix, TheSizeOfTheModelDoesNotMatter) {
    for (const auto size : {1e-4f, 1e4f}) {
        const auto matrix{glm::scale(glm::mat4{1.f}, glm::vec3{size, 2.f * size, size})};
        const auto decomposed{DecomposedMatrix::FromMatrix(matrix)};
        EXPECT_VEC3_NEAR(decomposed.Transform.Scale / size, glm::vec3(1.f, 2.f, 1.f), 1e-4f);
        EXPECT_EQ(decomposed.Skew, glm::mat3{1.f});
    }
}
