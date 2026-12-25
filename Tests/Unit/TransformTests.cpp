#include "DataStructures/Box.h"
#include "Support/GlmTesting.h"

#include "Components/BoundingBox.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/CoordinateUtils.h"
#include "Coordinates/Transform.h"

#include <entt/entt.hpp>
#include <gtest/gtest.h>

#include <random>
#include <vector>

namespace {

constexpr glm::vec3 AxisX{1.f, 0.f, 0.f};
constexpr glm::vec3 AxisY{0.f, 1.f, 0.f};
constexpr glm::vec3 AxisZ{0.f, 0.f, 1.f};

glm::quat Rotation(const float degrees, const glm::vec3 axis) {
    return glm::angleAxis(glm::radians(degrees), axis);
}

class RandomTransforms {
public:
    Transform Next() {
        return Transform{glm::vec3{_position(_random), _position(_random), _position(_random)},
                         Rotation(_angle(_random), glm::normalize(glm::vec3{_position(_random), _position(_random), 1.f})),
                         _scale(_random)};
    }

    // With a scale of its own along each axis.
    Transform NextNonUniform() {
        auto transform{Next()};
        transform.Scale = {_scale(_random), _scale(_random), _scale(_random)};
        return transform;
    }

    glm::vec3 NextPoint() { return {_position(_random), _position(_random), _position(_random)}; }

private:
    std::mt19937 _random{7};
    std::uniform_real_distribution<float> _position{-5.f, 5.f};
    std::uniform_real_distribution<float> _angle{-180.f, 180.f};
    std::uniform_real_distribution<float> _scale{0.5f, 2.f};
};

}

TEST(Transform, DefaultIsTheIdentity) {
    const Transform transform{};
    EXPECT_VEC3_NEAR(transform.TransformPosition({1.f, 2.f, 3.f}), glm::vec3(1.f, 2.f, 3.f), 0.f);
    EXPECT_MAT4_NEAR(transform.ToMatrix(), glm::mat4{1.f}, 0.f);
    EXPECT_EQ(transform.Scale, glm::vec3{1.f});
}

TEST(Transform, DefaultRotationIsTheIdentityQuaternion) {
    // The quaternion layout depends on GLM_FORCE_QUAT_DATA_XYZW: {0, 0, 0, 1} must mean w = 1.
    const Transform transform{};
    EXPECT_EQ(transform.Rotation.w, 1.f);
    EXPECT_EQ(transform.Rotation.x, 0.f);
}

TEST(Transform, AppliesScaleThenRotationThenTranslation) {
    const Transform transform{{10.f, 0.f, 0.f}, Rotation(90.f, AxisZ), 2.f};
    // (1, 0, 0) -> scaled (2, 0, 0) -> rotated (0, 2, 0) -> translated (10, 2, 0)
    EXPECT_VEC3_NEAR(transform.TransformPosition(AxisX), glm::vec3(10.f, 2.f, 0.f), 1e-5f);
}

TEST(Transform, MatrixMatchesTransformPosition) {
    RandomTransforms random{};
    for (int i{0}; i < 100; ++i) {
        const auto transform{random.NextNonUniform()};
        const auto point{random.NextPoint()};
        EXPECT_VEC3_NEAR(glm::vec3(transform.ToMatrix() * glm::vec4{point, 1.f}), transform.TransformPosition(point), 1e-4f);
    }
}

TEST(Transform, CumulateAppliesTheOtherTransformFirst) {
    const Transform parent{{0.f, 5.f, 0.f}, Rotation(90.f, AxisY), 3.f};
    const Transform child{{1.f, 0.f, 0.f}};
    const auto world{parent.Cumulate(child)};
    // The child offset (1, 0, 0) is scaled to (3, 0, 0) and rotated around Y to (0, 0, -3).
    EXPECT_VEC3_NEAR(world.Position, glm::vec3(0.f, 5.f, -3.f), 1e-5f);
    EXPECT_ROTATION_NEAR(world.Rotation, parent.Rotation, 1e-5f);
    EXPECT_VEC3_NEAR(world.Scale, glm::vec3(3.f), 1e-6f);
}

TEST(Transform, CumulateMatchesMatrixMultiplication) {
    RandomTransforms random{};
    for (int i{0}; i < 100; ++i) {
        const auto a{random.Next()};
        const auto b{random.Next()};
        EXPECT_MAT4_NEAR(a.Cumulate(b).ToMatrix(), a.ToMatrix() * b.ToMatrix(), 1e-3f);
    }
}

TEST(Transform, CumulateIsAssociative) {
    RandomTransforms random{};
    for (int i{0}; i < 100; ++i) {
        const auto a{random.Next()};
        const auto b{random.Next()};
        const auto c{random.Next()};
        EXPECT_TRANSFORM_NEAR(a.Cumulate(b).Cumulate(c), a.Cumulate(b.Cumulate(c)), 1e-3f);
    }
}

TEST(Transform, CumulateWithTheIdentityChangesNothing) {
    RandomTransforms random{};
    const auto transform{random.Next()};
    EXPECT_TRANSFORM_NEAR(transform.Cumulate(Transform{}), transform, 1e-6f);
    EXPECT_TRANSFORM_NEAR(Transform{}.Cumulate(transform), transform, 1e-6f);
}

TEST(Transform, ANonUniformScalePlacesTheChildrenButDoesNotSkewThem) {
    const Transform parent{{0.f, 1.f, 0.f}, Rotation(90.f, AxisY), {2.f, 3.f, 4.f}};
    const Transform child{{1.f, 1.f, 0.f}, Rotation(30.f, AxisZ), {1.f, 5.f, 1.f}};
    const auto world{parent.Cumulate(child)};
    // Where the parent puts the point, exactly.
    EXPECT_VEC3_NEAR(world.Position, glm::vec3(parent.ToMatrix() * glm::vec4(child.Position, 1.f)), 1e-5f);
    EXPECT_ROTATION_NEAR(world.Rotation, parent.Rotation * child.Rotation, 1e-5f);
    // Along the axes of the child: to be scaled along the ones of the parent they would be skewed.
    EXPECT_VEC3_NEAR(world.Scale, glm::vec3(2.f, 15.f, 4.f), 1e-5f);
}

TEST(Transform, AChildWithANonUniformScaleIsWhereTheMatricesPutIt) {
    RandomTransforms random{};
    for (int i{0}; i < 100; ++i) {
        const auto a{random.Next()};
        const auto b{random.NextNonUniform()};
        EXPECT_MAT4_NEAR(a.Cumulate(b).ToMatrix(), a.ToMatrix() * b.ToMatrix(), 1e-3f);
    }
}

TEST(Transform, RelativeToIsTheOppositeOfCumulate) {
    RandomTransforms random{};
    for (int i{0}; i < 100; ++i) {
        const auto parent{random.NextNonUniform()};
        const auto transform{random.NextNonUniform()};
        EXPECT_TRANSFORM_NEAR(parent.Cumulate(transform).RelativeTo(parent), transform, 1e-4f);
        EXPECT_TRANSFORM_NEAR(parent.Cumulate(transform.RelativeTo(parent)), transform, 1e-4f);
    }
}

TEST(Transform, InAParentWithoutSizeNothingIsInfinite) {
    const Transform flat{{1.f, 2.f, 3.f}, Rotation(0.f, AxisY), {1.f, 0.f, 2.f}};
    const auto relative{Transform{{2.f, 5.f, 5.f}, Rotation(0.f, AxisY), 4.f}.RelativeTo(flat)};
    EXPECT_VEC3_NEAR(relative.Position, glm::vec3(1.f, 0.f, 1.f), 1e-6f);
    EXPECT_VEC3_NEAR(relative.Scale, glm::vec3(4.f, 0.f, 2.f), 1e-6f);
}

TEST(Transform, InvertWithoutScaleUndoesThePlace) {
    RandomTransforms random{};
    for (int i{0}; i < 100; ++i) {
        const auto transform{random.NextNonUniform()};
        const auto inverse{transform.InvertWithoutScale()};
        EXPECT_EQ(inverse.Scale, glm::vec3{1.f});
        // A point is as far from it as it is from the origin, and in the same direction as it is seen from there.
        const auto point{random.NextPoint()};
        EXPECT_VEC3_NEAR(inverse.TransformPosition(transform.TransformPosition(point)), point * transform.Scale, 1e-4f);
    }
}

TEST(CoordinateUtils, WorldSpaceBoxFollowsTheWorldTransform) {
    entt::registry registry{};
    const auto entity{registry.create()};
    registry.emplace<BoundingBox>(entity, Box{{-1.f, -2.f, -3.f}, {1.f, 2.f, 3.f}});
    registry.emplace<WorldTransform>(entity).Value = Transform{{10.f, 0.f, 0.f}, Rotation(90.f, AxisZ), 2.f};

    // Scaled by 2, with the X and Y extents swapped by the rotation.
    const auto box{CoordUtils::ComputeWorldSpaceBox(entity, registry)};
    EXPECT_VEC3_NEAR(box.Min, glm::vec3(6.f, -2.f, -6.f), 1e-4f);
    EXPECT_VEC3_NEAR(box.Max, glm::vec3(14.f, 2.f, 6.f), 1e-4f);
}

TEST(CoordinateUtils, WorldSpaceBoxOfARotatedCubeGrows) {
    entt::registry registry{};
    const auto entity{registry.create()};
    registry.emplace<BoundingBox>(entity, Box{glm::vec3{-1.f}, glm::vec3{1.f}});
    registry.emplace<WorldTransform>(entity).Value = Transform{glm::vec3{0.f}, Rotation(45.f, AxisY)};

    const auto box{CoordUtils::ComputeWorldSpaceBox(entity, registry)};
    const float sqrt2{std::sqrt(2.f)};
    EXPECT_VEC3_NEAR(box.Max, glm::vec3(sqrt2, 1.f, sqrt2), 1e-5f);
}

TEST(CoordinateUtils, TransformBoxIsTheBoxOfTheTransformedVertices) {
    RandomTransforms random{};
    for (int i{0}; i < 200; ++i) {
        auto transform{random.Next()};
        if (i % 3 == 0) {
            transform.Scale = random.NextNonUniform().Scale * glm::vec3{1.f, -1.f, 1.f};
        }
        const auto corner{random.NextPoint()};
        const Box box{corner, corner + glm::abs(random.NextPoint())};
        std::vector<glm::vec3> vertices{};
        for (const auto& vertex : box.GetVertices()) {
            vertices.push_back(transform.TransformPosition(vertex));
        }
        const Box expected{vertices};
        const auto result{CoordUtils::TransformBox(box, transform)};
        EXPECT_VEC3_NEAR(result.Min, expected.Min, 1e-3f);
        EXPECT_VEC3_NEAR(result.Max, expected.Max, 1e-3f);
    }
}

TEST(CoordinateUtils, ANonUniformScaleIsAppliedToABox) {
    const auto box{CoordUtils::TransformBox(Box{glm::vec3{-1.f}, glm::vec3{1.f}}, Transform{{10.f, 0.f, 0.f}, Rotation(90.f, AxisZ), {1.f, 2.f, 3.f}})};
    EXPECT_VEC3_NEAR(box.Min, glm::vec3(8.f, -1.f, -3.f), 1e-5f);
    EXPECT_VEC3_NEAR(box.Max, glm::vec3(12.f, 1.f, 3.f), 1e-5f);
}
