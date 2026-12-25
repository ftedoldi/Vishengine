// The tree of the triangles of a mesh, and the point of its surface that is the nearest to a point: checked against looking at
// every triangle.

#include "Support/GlmTesting.h"

#include "Physics/Colliders/TriangleBvh.h"
#include "Shaders/GlslShaders/Particles/ColliderConstants.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

namespace {

struct Geometry {
    std::vector<glm::vec3> Vertices{};
    std::vector<uint32_t> Indices{};
};

// A square of 2 m in the plane of X and Z, around the origin, facing up: two triangles.
Geometry MakeSquare() {
    return {.Vertices = {{-1.f, 0.f, -1.f}, {1.f, 0.f, -1.f}, {1.f, 0.f, 1.f}, {-1.f, 0.f, 1.f}}, .Indices = {0, 2, 1, 0, 3, 2}};
}

// A sheet of side * side squares of 1 m with hills, from the origin: many triangles.
Geometry MakeHills(const uint32_t side) {
    Geometry hills{};
    for (uint32_t z{0}; z <= side; ++z) {
        for (uint32_t x{0}; x <= side; ++x) {
            hills.Vertices.emplace_back(x, std::sin(static_cast<float>(x) * 0.7f) + std::cos(static_cast<float>(z) * 0.4f), z);
        }
    }
    for (uint32_t z{0}; z < side; ++z) {
        for (uint32_t x{0}; x < side; ++x) {
            const auto corner{z * (side + 1) + x};
            hills.Indices.insert(hills.Indices.end(), {corner, corner + side + 1, corner + 1, corner + 1, corner + side + 1, corner + side + 2});
        }
    }
    return hills;
}

}

TEST(TriangleBvh, TheNearestPointOfATriangleIsInsideItOnASideOrACorner) {
    const auto square{MakeSquare()};
    const TriangleBvh tree{square.Vertices, square.Indices};
    ASSERT_EQ(tree.GetTriangleCount(), 2u);

    // Over the inside of a triangle: right under the point.
    const auto over{tree.FindClosest({0.3f, 2.f, -0.5f}, 10.f)};
    ASSERT_TRUE(over);
    EXPECT_VEC3_NEAR(over->Point, glm::vec3(0.3f, 0.f, -0.5f), 1e-6f);
    EXPECT_NEAR(over->Distance, 2.f, 1e-6f);
    EXPECT_VEC3_NEAR(over->Normal, glm::vec3(0.f, 1.f, 0.f), 1e-6f);

    // Under it: the same, the triangles have two sides.
    const auto under{tree.FindClosest({0.3f, -2.f, -0.5f}, 10.f)};
    ASSERT_TRUE(under);
    EXPECT_VEC3_NEAR(under->Point, glm::vec3(0.3f, 0.f, -0.5f), 1e-6f);

    // Beyond a side, and beyond a corner.
    const auto besideASide{tree.FindClosest({3.f, 1.f, 0.2f}, 10.f)};
    ASSERT_TRUE(besideASide);
    EXPECT_VEC3_NEAR(besideASide->Point, glm::vec3(1.f, 0.f, 0.2f), 1e-6f);
    EXPECT_NEAR(besideASide->Distance, std::sqrt(5.f), 1e-6f);
    const auto beyondACorner{tree.FindClosest({-2.f, 0.f, -3.f}, 10.f)};
    ASSERT_TRUE(beyondACorner);
    EXPECT_VEC3_NEAR(beyondACorner->Point, glm::vec3(-1.f, 0.f, -1.f), 1e-6f);

    // On the diagonal that the two triangles share: one point, whichever of the two it is found on.
    const auto overTheDiagonal{tree.FindClosest({0.5f, 1.f, 0.5f}, 10.f)};
    ASSERT_TRUE(overTheDiagonal);
    EXPECT_VEC3_NEAR(overTheDiagonal->Point, glm::vec3(0.5f, 0.f, 0.5f), 1e-6f);
}

TEST(TriangleBvh, NothingIsFoundFurtherThanAsked) {
    const auto square{MakeSquare()};
    const TriangleBvh tree{square.Vertices, square.Indices};
    EXPECT_FALSE(tree.FindClosest({0.f, 2.f, 0.f}, 1.9f));
    EXPECT_TRUE(tree.FindClosest({0.f, 2.f, 0.f}, 2.1f));
    EXPECT_FALSE(tree.FindClosest({50.f, 0.f, 0.f}, 10.f));
}

TEST(TriangleBvh, AMeshWithoutTrianglesHasNothingToFind) {
    constexpr TriangleBvh empty{};
    EXPECT_FALSE(empty.FindClosest(glm::vec3{0.f}, 10.f));
    EXPECT_TRUE(empty.GetNodes().empty());

    // Triangles without an area are left out: three points on a line, and twice the same corner.
    const std::vector vertices{glm::vec3{0.f}, glm::vec3{1.f, 0.f, 0.f}, glm::vec3{2.f, 0.f, 0.f}};
    const std::vector<uint32_t> indices{0, 1, 2, 0, 0, 1};
    const TriangleBvh flat{vertices, indices};
    EXPECT_EQ(flat.GetTriangleCount(), 0u);
    EXPECT_FALSE(flat.FindClosest(glm::vec3{0.f}, 10.f));
}

TEST(TriangleBvh, TheTreeFindsWhatLookingAtEveryTriangleFinds) {
    // 800 triangles: a tree several levels deep.
    const auto hills{MakeHills(20)};
    const TriangleBvh tree{hills.Vertices, hills.Indices};
    ASSERT_EQ(tree.GetTriangleCount(), 800u);
    EXPECT_GT(tree.GetNodes().size(), 200u);
    EXPECT_VEC3_NEAR(tree.GetLower(), glm::vec3(0.f, -2.f, 0.f), 0.1f);
    EXPECT_VEC3_NEAR(tree.GetUpper(), glm::vec3(20.f, 2.f, 20.f), 0.1f);

    // The same search, one triangle at a time: a tree of one triangle for each.
    std::vector<TriangleBvh> each{};
    for (auto i{0uz}; i < hills.Indices.size(); i += 3) {
        each.emplace_back(hills.Vertices, std::span{hills.Indices}.subspan(i, 3));
    }
    std::mt19937 random{3};
    std::uniform_real_distribution<float> where{-5.f, 25.f};
    std::uniform_real_distribution<float> height{-6.f, 6.f};
    for (int i{0}; i < 500; ++i) {
        const glm::vec3 point{where(random), height(random), where(random)};
        auto expected{1e9f};
        for (const auto& one : each) {
            if (const auto found{one.FindClosest(point, 1e4f)}) {
                expected = std::min(expected, found->Distance);
            }
        }
        const auto found{tree.FindClosest(point, 1e4f)};
        ASSERT_TRUE(found) << "point " << i;
        ASSERT_NEAR(found->Distance, expected, 1e-4f) << "point " << i;
        ASSERT_NEAR(glm::distance(found->Point, point), found->Distance, 1e-4f) << "point " << i;
        // And only as far as asked.
        ASSERT_EQ(static_cast<bool>(tree.FindClosest(point, 3.f)), expected < 3.f) << "point " << i;
    }
}

TEST(TriangleBvh, AMeshWithANonUniformScaleIsTheOneOfItsScaledTriangles) {
    const auto hills{MakeHills(20)};
    const TriangleBvh tree{hills.Vertices, hills.Indices};
    constexpr glm::vec3 scale{0.5f, 3.f, 1.5f};
    auto vertices{hills.Vertices};
    for (auto& vertex : vertices) {
        vertex *= scale;
    }
    const TriangleBvh scaled{vertices, hills.Indices};
    std::mt19937 random{4};
    std::uniform_real_distribution<float> where{-5.f, 30.f};
    for (int i{0}; i < 500; ++i) {
        const glm::vec3 point{where(random) * 0.5f, where(random) - 12.f, where(random)};
        const auto expected{scaled.FindClosest(point, 1e4f)};
        const auto found{tree.FindClosest(point, 1e4f, scale)};
        ASSERT_TRUE(expected && found) << "point " << i;
        ASSERT_NEAR(found->Distance, expected->Distance, 1e-4f) << "point " << i;
        ASSERT_NEAR(glm::distance(found->Point, point), found->Distance, 1e-4f) << "point " << i;
        ASSERT_EQ(static_cast<bool>(tree.FindClosest(point, 3.f, scale)), expected->Distance < 3.f) << "point " << i;
    }
}

TEST(TriangleBvh, TheLeavesHaveAFewTrianglesEachAndAllOfThemOnce) {
    const auto hills{MakeHills(20)};
    const TriangleBvh tree{hills.Vertices, hills.Indices};
    uint32_t triangles{0};
    for (const auto& node : tree.GetNodes()) {
        if (node.Count > 0.f) {
            EXPECT_LE(node.Count, static_cast<float>(VE::Collider::BvhLeafSize));
            // In order: the leaves share the triangles out without gaps.
            EXPECT_EQ(node.First, static_cast<float>(triangles));
            triangles += static_cast<uint32_t>(node.Count);
        }
    }
    EXPECT_EQ(triangles, 800u);
    EXPECT_EQ(tree.GetVertices().size(), 2400u);
}
