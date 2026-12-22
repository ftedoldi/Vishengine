#include "AssetStores/MeshStore.h"
#include "Support/GlmTesting.h"

#include "AssetStores/MeshShapes.h"
#include "DataStructures/Box.h"

#include <glm/ext/scalar_constants.hpp>
#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace {

struct Triangle {
    glm::vec3 A{};
    glm::vec3 B{};
    glm::vec3 C{};

    // Its length is twice the area. Seen from where it points, the vertices are counterclockwise.
    [[nodiscard]] glm::vec3 Normal() const { return glm::cross(B - A, C - A); }

    [[nodiscard]] glm::vec3 Center() const { return (A + B + C) / 3.f; }
};

std::vector<Triangle> TrianglesOf(const RawMeshData& mesh) {
    std::vector<Triangle> triangles{};
    for (std::size_t i{0}; i + 2 < mesh.Indices.size(); i += 3) {
        triangles.push_back({mesh.Vertices[mesh.Indices[i]], mesh.Vertices[mesh.Indices[i + 1]], mesh.Vertices[mesh.Indices[i + 2]]});
    }
    return triangles;
}

// Of a closed surface: positive when the triangles face outwards (divergence theorem).
float VolumeOf(const RawMeshData& mesh) {
    float volume{0.f};
    for (const auto& triangle : TrianglesOf(mesh)) {
        volume += glm::dot(triangle.A, glm::cross(triangle.B, triangle.C)) / 6.f;
    }
    return volume;
}

// The edges, by the position of their vertices (the copies of a vertex, e.g. on the seam of a sphere, are the same point), that are
// not shared with a neighbor triangle that goes the opposite way. None on a closed surface where all the triangles face the same side.
std::size_t CountOpenEdges(const RawMeshData& mesh) {
    using Point = std::tuple<long, long, long>;
    const auto pointOf{[](const glm::vec3 v) { return Point{std::lround(v.x * 1e4f), std::lround(v.y * 1e4f), std::lround(v.z * 1e4f)}; }};
    std::map<std::pair<Point, Point>, int> edges{};
    for (const auto& triangle : TrianglesOf(mesh)) {
        const std::array corners{pointOf(triangle.A), pointOf(triangle.B), pointOf(triangle.C)};
        for (std::size_t i{0}; i < 3; ++i) {
            ++edges[{corners[i], corners[(i + 1) % 3]}];
        }
    }
    std::size_t openEdges{0};
    for (const auto& [edge, count] : edges) {
        const auto opposite{edges.find({edge.second, edge.first})};
        if (count != 1 || opposite == edges.end() || opposite->second != 1) {
            ++openEdges;
        }
    }
    return openEdges;
}

struct NamedShape {
    std::string Name{};
    RawMeshData Mesh{};
};

std::vector<NamedShape> AllShapes() {
    return {{"Box", MeshShapes::MakeBox({1.f, 2.f, 3.f})},
            {"Sphere", MeshShapes::MakeSphere(1.5f)},
            {"CoarseSphere", MeshShapes::MakeSphere(1.f, 3, 2)},
            {"Plane", MeshShapes::MakePlane({4.f, 5.f})},
            {"Grid", MeshShapes::MakeGrid({4.f, 5.f}, {3, 2})}};
}

// The ones that lie on the floor: a surface with a border, that faces up.
bool IsFlat(const std::string& name) {
    return name == "Plane" || name == "Grid";
}

}

TEST(MeshShapes, EveryVertexHasANormalAndTextureCoordinates) {
    for (const auto& [name, mesh] : AllShapes()) {
        SCOPED_TRACE(name);
        ASSERT_FALSE(mesh.Vertices.empty());
        EXPECT_EQ(mesh.Normals.size(), mesh.Vertices.size());
        EXPECT_EQ(mesh.TextureCoords.size(), mesh.Vertices.size());
        for (const auto normal : mesh.Normals) {
            EXPECT_NEAR(glm::length(normal), 1.f, 1e-5f);
        }
        for (const auto coords : mesh.TextureCoords) {
            EXPECT_TRUE(coords.x >= 0.f && coords.x <= 1.f && coords.y >= 0.f && coords.y <= 1.f) << coords.x << ", " << coords.y;
        }
    }
}

TEST(MeshShapes, AreMadeOfRealTriangles) {
    for (const auto& [name, mesh] : AllShapes()) {
        SCOPED_TRACE(name);
        ASSERT_FALSE(mesh.Indices.empty());
        EXPECT_EQ(mesh.Indices.size() % 3, 0u);
        for (const auto index : mesh.Indices) {
            EXPECT_LT(index, mesh.Vertices.size());
        }
        for (const auto& triangle : TrianglesOf(mesh)) {
            EXPECT_GT(glm::length(triangle.Normal()), 1e-4f) << "no triangle without area, e.g. on the poles of a sphere";
        }
    }
}

TEST(MeshShapes, TrianglesFaceOutwards) {
    for (const auto& [name, mesh] : AllShapes()) {
        SCOPED_TRACE(name);
        for (const auto& triangle : TrianglesOf(mesh)) {
            const auto outwards{IsFlat(name) ? glm::vec3{0.f, 1.f, 0.f} : triangle.Center()};
            EXPECT_GT(glm::dot(triangle.Normal(), outwards), 0.f);
        }
    }
}

TEST(MeshShapes, BoxesAndSpheresAreClosed) {
    for (const auto& [name, mesh] : AllShapes()) {
        if (!IsFlat(name)) {
            SCOPED_TRACE(name);
            EXPECT_EQ(CountOpenEdges(mesh), 0u);
        }
    }
    EXPECT_EQ(CountOpenEdges(MeshShapes::MakePlane({1.f, 1.f})), 4u) << "the check finds the border of a surface that is not closed";
}

TEST(MeshShapes, BoxHasItsSizeAndFlatFaces) {
    const auto mesh{MeshShapes::MakeBox({1.f, 2.f, 3.f})};
    EXPECT_EQ(mesh.Vertices.size(), 24u);
    EXPECT_EQ(mesh.Indices.size(), 36u);
    const Box bounds{mesh.Vertices};
    EXPECT_VEC3_NEAR(bounds.Min, glm::vec3(-1.f, -2.f, -3.f), 1e-6f);
    EXPECT_VEC3_NEAR(bounds.Max, glm::vec3(1.f, 2.f, 3.f), 1e-6f);
    EXPECT_NEAR(VolumeOf(mesh), 2.f * 4.f * 6.f, 1e-4f);
    // Each vertex has the normal of its face.
    for (std::size_t i{0}; i < mesh.Indices.size(); i += 3) {
        const auto faceNormal{glm::normalize(TrianglesOf(mesh)[i / 3].Normal())};
        for (std::size_t corner{0}; corner < 3; ++corner) {
            EXPECT_VEC3_NEAR(mesh.Normals[mesh.Indices[i + corner]], faceNormal, 1e-5f);
        }
    }
}

TEST(MeshShapes, SphereHasItsRadiusAndSmoothNormals) {
    constexpr float radius{1.5f};
    const auto mesh{MeshShapes::MakeSphere(radius, 32, 16)};
    for (std::size_t i{0}; i < mesh.Vertices.size(); ++i) {
        EXPECT_NEAR(glm::length(mesh.Vertices[i]), radius, 1e-5f);
        EXPECT_VEC3_NEAR(mesh.Normals[i], mesh.Vertices[i] / radius, 1e-5f);
    }
    // Two triangles for each cell of the grid, but one next to the poles.
    EXPECT_EQ(mesh.Indices.size(), 32u * (2u * 16u - 2u) * 3u);
    const Box bounds{mesh.Vertices};
    EXPECT_VEC3_NEAR(bounds.Min, glm::vec3{-radius}, 1e-5f);
    EXPECT_VEC3_NEAR(bounds.Max, glm::vec3{radius}, 1e-5f);
    // A bit less than the real sphere, which the vertices are on.
    constexpr auto sphereVolume{4.f / 3.f * glm::pi<float>() * radius * radius * radius};
    EXPECT_LT(VolumeOf(mesh), sphereVolume);
    EXPECT_GT(VolumeOf(mesh), 0.97f * sphereVolume);
}

TEST(MeshShapes, PlaneLiesOnTheFloor) {
    const auto mesh{MeshShapes::MakePlane({4.f, 5.f})};
    EXPECT_EQ(mesh.Vertices.size(), 4u);
    EXPECT_EQ(mesh.Indices.size(), 6u);
    const Box bounds{mesh.Vertices};
    EXPECT_VEC3_NEAR(bounds.Min, glm::vec3(-4.f, 0.f, -5.f), 1e-6f);
    EXPECT_VEC3_NEAR(bounds.Max, glm::vec3(4.f, 0.f, 5.f), 1e-6f);
    for (const auto normal : mesh.Normals) {
        EXPECT_VEC3_NEAR(normal, glm::vec3(0.f, 1.f, 0.f), 1e-6f);
    }
}

TEST(MeshShapes, GridIsThePlaneDividedIntoSquares) {
    constexpr glm::uvec2 segments{3, 2};
    const auto mesh{MeshShapes::MakeGrid({4.f, 5.f}, segments)};
    ASSERT_EQ(mesh.Vertices.size(), 4u * 3u);
    EXPECT_EQ(mesh.Indices.size(), 3u * 2u * 6u);
    // Row after row along Z, each along X: what a cloth relies on to move the vertex of each of its particles.
    for (uint32_t row{0}; row <= segments.y; ++row) {
        for (uint32_t column{0}; column <= segments.x; ++column) {
            SCOPED_TRACE(testing::Message() << "column " << column << ", row " << row);
            const auto vertex{row * (segments.x + 1) + column};
            const glm::vec2 coords{static_cast<float>(column) / 3.f, static_cast<float>(row) / 2.f};
            EXPECT_VEC3_NEAR(mesh.Vertices[vertex], glm::vec3(-4.f + 8.f * coords.x, 0.f, -5.f + 10.f * coords.y), 1e-6f);
            EXPECT_NEAR(mesh.TextureCoords[vertex].x, coords.x, 1e-6f);
            EXPECT_NEAR(mesh.TextureCoords[vertex].y, coords.y, 1e-6f);
            EXPECT_VEC3_NEAR(mesh.Normals[vertex], glm::vec3(0.f, 1.f, 0.f), 0.f);
        }
    }
    // The triangles cover the rectangle once, with nothing but its border open.
    float doubleArea{0.f};
    for (const auto& triangle : TrianglesOf(mesh)) {
        doubleArea += glm::length(triangle.Normal());
    }
    EXPECT_NEAR(doubleArea / 2.f, 8.f * 10.f, 1e-4f);
    EXPECT_EQ(CountOpenEdges(mesh), 2u * (3u + 2u));
}
