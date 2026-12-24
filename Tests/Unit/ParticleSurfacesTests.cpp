// The tube that draws a rope: how it is made, and how it goes along the particles. The surface of a cloth is tested with the system that
// moves it (ParticleMeshSystemTests).

#include "Support/GlmTesting.h"

#include "Components/Physics/Rope.h"
#include "RenderingComponents/ParticleSurfaces.h"
#include "Shaders/GlslShaders/Particles/RopeConstants.h"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <tuple>
#include <utility>
#include <vector>

namespace {

using VE::RopeTube::EndRings;
using VE::RopeTube::Sides;

constexpr uint32_t RingVertices{Sides + 1};

constexpr Rope SmallRope{.Length = 2.f, .Segments = 10, .Radius = 0.05f};

struct Tube {
    std::vector<glm::vec3> Vertices{};
    std::vector<glm::vec3> Normals{};

    // The vertex where the ring around a particle begins.
    [[nodiscard]] static std::size_t FirstOf(const std::size_t particle) { return (EndRings + particle) * RingVertices; }
};

Tube MakeTube(const Rope& rope, const std::vector<glm::vec3>& particles, const float metersToMesh = 1.f) {
    Tube tube{.Vertices = std::vector<glm::vec3>(VE::ParticleSurfaces::CountVertices(rope)),
              .Normals = std::vector<glm::vec3>(VE::ParticleSurfaces::CountVertices(rope))};
    VE::ParticleSurfaces::MoveVertices(rope, particles, metersToMesh, tube.Vertices, tube.Normals);
    return tube;
}

std::vector<glm::vec3> MakeLine(const glm::vec3 start, const glm::vec3 step, const uint32_t count) {
    std::vector<glm::vec3> particles{};
    for (uint32_t i{0}; i < count; ++i) {
        particles.push_back(start + step * static_cast<float>(i));
    }
    return particles;
}

glm::vec3 ClosestOnSegment(const glm::vec3 point, const glm::vec3 start, const glm::vec3 end) {
    const auto along{end - start};
    return start + along * glm::clamp(glm::dot(point - start, along) / glm::dot(along, along), 0.f, 1.f);
}

}

TEST(ParticleSurfaces, AStraightRopeIsAsFarFromItsMiddleEverywhere) {
    const auto mesh{VE::ParticleSurfaces::MakeMesh(SmallRope)};
    ASSERT_EQ(mesh.Vertices.size(), VE::ParticleSurfaces::CountVertices(SmallRope));
    ASSERT_EQ(mesh.Normals.size(), mesh.Vertices.size());
    ASSERT_EQ(mesh.TextureCoords.size(), mesh.Vertices.size());
    // Its ends are half spheres.
    for (auto i{0uz}; i < mesh.Vertices.size(); ++i) {
        const auto fromTheMiddle{mesh.Vertices[i] - ClosestOnSegment(mesh.Vertices[i], glm::vec3{0.f}, {SmallRope.Length, 0.f, 0.f})};
        EXPECT_NEAR(glm::length(fromTheMiddle), SmallRope.Radius, 1e-6f) << i;
        EXPECT_VEC3_NEAR(mesh.Normals[i], fromTheMiddle / SmallRope.Radius, 1e-5f) << i;
    }
    // From a tip to the other.
    const auto [left, right]{std::ranges::minmax(mesh.Vertices, {}, &glm::vec3::x)};
    EXPECT_NEAR(left.x, -SmallRope.Radius, 1e-6f);
    EXPECT_NEAR(right.x, SmallRope.Length + SmallRope.Radius, 1e-6f);
}

TEST(ParticleSurfaces, TheTrianglesOfATubeFaceOutwardsAndCloseIt) {
    const auto mesh{VE::ParticleSurfaces::MakeMesh(SmallRope)};
    ASSERT_EQ(mesh.Indices.size() % 3, 0u);
    // By place: the first and the last vertex of a ring are in the same one, and so are all the ones of a tip.
    const auto placeOf{[&](const uint32_t index) {
        const auto rounded{glm::round(mesh.Vertices[index] * 1e4f)};
        return std::tuple{rounded.x, rounded.y, rounded.z};
    }};
    std::map<std::pair<std::tuple<float, float, float>, std::tuple<float, float, float>>, int> edges{};
    for (auto i{0uz}; i < mesh.Indices.size(); i += 3) {
        const std::array corners{mesh.Indices[i], mesh.Indices[i + 1], mesh.Indices[i + 2]};
        const auto front{glm::cross(mesh.Vertices[corners[1]] - mesh.Vertices[corners[0]], mesh.Vertices[corners[2]] - mesh.Vertices[corners[0]])};
        ASSERT_GT(glm::length(front), 1e-7f) << "a triangle with no surface: " << i / 3;
        EXPECT_GT(glm::dot(front, mesh.Normals[corners[0]] + mesh.Normals[corners[1]] + mesh.Normals[corners[2]]), 0.f) << i / 3;
        for (const auto corner : {0uz, 1uz, 2uz}) {
            ++edges[{placeOf(corners[corner]), placeOf(corners[(corner + 1) % 3])}];
        }
    }
    // Every side of a triangle is the one of another, the other way around.
    for (const auto& [edge, count] : edges) {
        EXPECT_EQ(count, 1);
        EXPECT_TRUE(edges.contains({edge.second, edge.first}));
    }
}

TEST(ParticleSurfaces, TheTextureOfARopeIsNotStretched) {
    const auto mesh{VE::ParticleSurfaces::MakeMesh(SmallRope)};
    const auto circumference{glm::two_pi<float>() * SmallRope.Radius};
    const auto& coords{mesh.TextureCoords};
    for (uint32_t particle{0}; particle <= SmallRope.Segments; ++particle) {
        const auto first{Tube::FirstOf(particle)};
        EXPECT_FLOAT_EQ(coords[first].x, 0.f);
        EXPECT_FLOAT_EQ(coords[first + Sides].x, 1.f);
        EXPECT_NEAR(coords[first].y * circumference, mesh.Vertices[first].x, 1e-5f);
    }
    // The tips are a quarter of a turn further.
    EXPECT_FLOAT_EQ(coords.front().y, -0.25f);
    EXPECT_NEAR(coords.back().y, SmallRope.Length / circumference + 0.25f, 1e-5f);
}

TEST(ParticleSurfaces, ATubeGoesInEveryDirection) {
    for (const auto direction : {glm::vec3{1.f, 0.f, 0.f}, glm::vec3{-1.f, 0.f, 0.f}, glm::vec3{0.f, 1.f, 0.f}, glm::vec3{0.f, -1.f, 0.f}, glm::vec3{0.f, 0.f, 1.f},
                                 glm::vec3{0.f, 0.f, -1.f}, glm::normalize(glm::vec3{0.3f, -0.9f, 0.1f})}) {
        const glm::vec3 start{3.f, -2.f, 1.f};
        const auto particles{MakeLine(start, direction * 0.2f, SmallRope.Segments + 1)};
        const auto tube{MakeTube(SmallRope, particles)};
        for (auto i{0uz}; i < tube.Vertices.size(); ++i) {
            const auto fromTheMiddle{tube.Vertices[i] - ClosestOnSegment(tube.Vertices[i], particles.front(), particles.back())};
            ASSERT_NEAR(glm::length(fromTheMiddle), SmallRope.Radius, 1e-5f) << i;
            ASSERT_VEC3_NEAR(tube.Normals[i], fromTheMiddle / SmallRope.Radius, 1e-3f) << i;
        }
    }
}

TEST(ParticleSurfaces, TheSidesOfATubeDoNotTurnAroundIt) {
    // Coils around Y, going down: its direction goes all around and passes near every axis.
    constexpr Rope rope{.Length = 10.f, .Segments = 200, .Radius = 0.02f};
    std::vector<glm::vec3> particles{};
    for (uint32_t i{0}; i <= rope.Segments; ++i) {
        const auto angle{0.15f * static_cast<float>(i)};
        particles.emplace_back(std::cos(angle), -0.0005f * static_cast<float>(i * i), std::sin(angle));
    }
    const auto tube{MakeTube(rope, particles)};
    const auto directionAt{[&](const std::size_t i) { return glm::normalize(particles[std::min<std::size_t>(i + 1, rope.Segments)] - particles[std::max(i, 1uz) - 1]); }};
    for (auto i{0uz}; i < rope.Segments; ++i) {
        // Where a ring begins moves as much as the direction of the rope does, and no more.
        const auto turned{glm::distance(tube.Normals[Tube::FirstOf(i)], tube.Normals[Tube::FirstOf(i + 1)])};
        EXPECT_LE(turned, 1.05f * glm::distance(directionAt(i), directionAt(i + 1)) + 1e-4f) << i;
    }
}

TEST(ParticleSurfaces, ARopeFoldedOntoItselfStillHasATube) {
    const Rope rope{.Length = 4.f, .Segments = 4, .Radius = 0.1f};
    for (const auto& particles : {std::vector<glm::vec3>{{0.f, 0.f, 0.f}, {1.f, 0.f, 0.f}, {2.f, 0.f, 0.f}, {1.f, 0.f, 0.f}, {0.f, 0.f, 0.f}},
                                  std::vector<glm::vec3>(5, glm::vec3{1.f, 2.f, 3.f}),
                                  std::vector<glm::vec3>{{0.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {1.f, 1.f, 0.f}, {1.f, 0.f, 0.f}, {1.f, 0.f, 1.f}}}) {
        const auto tube{MakeTube(rope, particles)};
        for (auto i{0uz}; i < tube.Vertices.size(); ++i) {
            ASSERT_NEAR(glm::length(tube.Normals[i]), 1.f, 1e-5f) << i;
            const auto particle{std::clamp<std::size_t>(i / RingVertices, EndRings, EndRings + rope.Segments) - EndRings};
            ASSERT_NEAR(glm::distance(tube.Vertices[i], particles[particle]), rope.Radius, 1e-5f) << i;
        }
    }
}

TEST(ParticleSurfaces, TheThicknessOfARopeIsInMeters) {
    const auto particles{MakeLine(glm::vec3{0.f}, {0.1f, 0.f, 0.f}, SmallRope.Segments + 1)};
    // In a mesh whose entity is twice as large.
    const auto tube{MakeTube(SmallRope, particles, 0.5f)};
    EXPECT_NEAR(glm::distance(tube.Vertices[Tube::FirstOf(3)], particles[3]), 0.5f * SmallRope.Radius, 1e-6f);

    // One that goes through everything is seen too.
    constexpr Rope withoutThickness{.Segments = 10, .Radius = 0.f};
    EXPECT_NEAR(glm::distance(MakeTube(withoutThickness, particles).Vertices[Tube::FirstOf(3)], particles[3]), VE::RopeTube::LeastRadius, 1e-6f);
}
