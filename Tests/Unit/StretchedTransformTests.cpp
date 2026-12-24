#include "Coordinates/StretchedTransform.h"
#include "Coordinates/Transform.h"
#include "Support/GlmTesting.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <gtest/gtest.h>

#include <array>

namespace {

const glm::mat4 Placed{Transform{{1.f, -2.f, 3.f}, glm::angleAxis(glm::radians(50.f), glm::normalize(glm::vec3{1.f, 2.f, -0.5f})), 0.7f}.ToMatrix()};

// The two parts do together what the matrix does, and the first is a transform like the others.
void ExpectSame(const StretchedTransform& divided, const glm::mat4& matrix) {
    for (const auto point : {glm::vec3{0.f}, glm::vec3{1.f, 0.f, 0.f}, glm::vec3{0.f, 1.f, 0.f}, glm::vec3{0.f, 0.f, 1.f}, glm::vec3{-2.f, 3.f, 0.5f}}) {
        EXPECT_VEC3_NEAR(divided.Place.TransformPosition(divided.Stretch * point), glm::vec3(matrix * glm::vec4(point, 1.f)), 1e-4f);
    }
    EXPECT_NEAR(glm::length(divided.Place.Rotation), 1.f, 1e-5f);
    EXPECT_TRUE(glm::all(glm::greaterThanEqual(divided.Place.Scale, glm::vec3{0.f})));
}

}

TEST(StretchedTransform, ATransformIsNotStretched) {
    const auto divided{StretchedTransform::FromMatrix(Placed)};
    EXPECT_EQ(divided.Stretch, glm::mat3{1.f}) << "exactly";
    EXPECT_VEC3_NEAR(divided.Place.Scale, glm::vec3(0.7f), 1e-5f);
    ExpectSame(divided, Placed);
}

TEST(StretchedTransform, AScaleOfItsOwnAlongEachAxisIsStillATransform) {
    const auto matrix{Placed * glm::scale(glm::mat4{1.f}, glm::vec3{1.f, 2.f, 3.f})};
    const auto divided{StretchedTransform::FromMatrix(matrix)};
    ExpectSame(divided, matrix);
    EXPECT_VEC3_NEAR(divided.Place.Scale, glm::vec3(0.7f, 1.4f, 2.1f), 1e-5f);
    EXPECT_ROTATION_NEAR(divided.Place.Rotation, StretchedTransform::FromMatrix(Placed).Place.Rotation, 1e-4f);
    EXPECT_EQ(divided.Stretch, glm::mat3{1.f}) << "exactly";
}

TEST(StretchedTransform, WhatIsLeftCanBeAnything) {
    glm::mat4 shear{1.f};
    shear[1][0] = 0.8f;
    shear[2][1] = -0.3f;
    for (const auto& change : {// Turned after it was stretched: a shear.
                               glm::scale(glm::mat4{1.f}, glm::vec3{1.f, 4.f, 1.f}) * glm::rotate(glm::mat4{1.f}, 0.6f, glm::vec3{0.f, 0.f, 1.f}), shear,
                               // Reflections.
                               glm::scale(glm::mat4{1.f}, glm::vec3{-1.f, 1.f, 1.f}), glm::scale(glm::mat4{1.f}, glm::vec3{-1.f}),
                               glm::scale(glm::mat4{1.f}, glm::vec3{1.f, -2.f, 0.5f}),
                               // Flat, and a line.
                               glm::scale(glm::mat4{1.f}, glm::vec3{0.f, 1.f, 1.f}), glm::scale(glm::mat4{1.f}, glm::vec3{1.f, 0.f, 1.f}),
                               glm::scale(glm::mat4{1.f}, glm::vec3{1.f, 2.f, 0.f}), glm::scale(glm::mat4{1.f}, glm::vec3{0.f, 1.f, 0.f})}) {
        ExpectSame(StretchedTransform::FromMatrix(Placed * change), Placed * change);
    }
}

TEST(StretchedTransform, APointIsATransformWithoutSize) {
    const auto matrix{glm::translate(glm::mat4{1.f}, glm::vec3{1.f, 2.f, 3.f}) * glm::scale(glm::mat4{1.f}, glm::vec3{0.f})};
    const auto divided{StretchedTransform::FromMatrix(matrix)};
    EXPECT_EQ(divided.Place.Scale, glm::vec3{0.f});
    ExpectSame(divided, matrix);
}

TEST(StretchedTransform, TwoStretchesAreTheSameButForRounding) {
    auto other{glm::mat3{1.f}};
    other[1][0] = 1e-5f;
    EXPECT_TRUE(AreSameStretch(glm::mat3{1.f}, other));
    other[1][0] = 1e-3f;
    EXPECT_FALSE(AreSameStretch(glm::mat3{1.f}, other));
}

TEST(StretchedTransform, TheSizeOfTheModelDoesNotMatter) {
    for (const auto size : {1e-4f, 1e4f}) {
        const auto matrix{glm::scale(glm::mat4{1.f}, glm::vec3{size, 2.f * size, size})};
        const auto divided{StretchedTransform::FromMatrix(matrix)};
        EXPECT_VEC3_NEAR(divided.Place.Scale / size, glm::vec3(1.f, 2.f, 1.f), 1e-4f);
        EXPECT_EQ(divided.Stretch, glm::mat3{1.f});
    }
}
