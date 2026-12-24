#include "ParticleSurfaces.h"

#include "AssetStores/MeshShapes.h"
#include "Shaders/GlslShaders/Particles/RopeConstants.h"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

using VE::RopeTube::EndRings;

// The vertices of a ring: the last one is the first one again.
constexpr uint32_t RingVertices{VE::RopeTube::Sides + 1};

// One of the rings of the tube of a rope.
struct Ring {
    glm::vec3 Center{};

    // The direction of the rope, and one at right angles to it, where the ring begins.
    glm::vec3 Tangent{};
    glm::vec3 Normal{};

    // 0 around the rope, up to a right angle towards the tips of its ends, where the ring is a point.
    float Tilt{};
};

// The part of a direction that is at right angles to the rope, or any such direction when there is none.
glm::vec3 CarryAlong(const glm::vec3 normal, const glm::vec3 tangent) {
    const auto carried{normal - tangent * glm::dot(normal, tangent)};
    const auto length{glm::length(carried)};
    if (length > 1e-3f) {
        return carried / length;
    }
    const auto axis{std::abs(tangent.y) < 0.9f ? glm::vec3{0.f, 1.f, 0.f} : glm::vec3{0.f, 0.f, 1.f}};
    return glm::normalize(axis - tangent * glm::dot(axis, tangent));
}

// How much a ring is tilted that is this many rings from the last one around the rope.
float FindTilt(const uint32_t ringsToTheEnd) {
    return glm::half_pi<float>() * static_cast<float>(ringsToTheEnd) / static_cast<float>(EndRings);
}

void WriteRing(const Ring& ring, const float radius, const std::span<glm::vec3> vertices, const std::span<glm::vec3> normals) {
    const auto binormal{glm::cross(ring.Tangent, ring.Normal)};
    for (uint32_t vertex{0}; vertex < RingVertices; ++vertex) {
        const auto angle{glm::two_pi<float>() * static_cast<float>(vertex % VE::RopeTube::Sides) / static_cast<float>(VE::RopeTube::Sides)};
        const auto outwards{ring.Normal * std::cos(angle) + binormal * std::sin(angle)};
        normals[vertex] = outwards * std::cos(ring.Tilt) + ring.Tangent * std::sin(ring.Tilt);
        vertices[vertex] = ring.Center + normals[vertex] * radius;
    }
}

uint32_t CountRings(const Rope& rope) { return VE::ParticleSurfaces::CountParticles(rope) + 2 * EndRings; }

// Around the tube once, and as far along it for the same length.
std::vector<glm::vec2> MakeTubeCoords(const Rope& rope) {
    const auto circumference{glm::two_pi<float>() * VE::ParticleSurfaces::FindDrawnRadius(rope)};
    const auto segmentLength{rope.Length / static_cast<float>(rope.Segments)};
    std::vector<glm::vec2> coords{};
    coords.reserve(CountRings(rope) * RingVertices);
    for (uint32_t ring{0}; ring < CountRings(rope); ++ring) {
        // Along the round ends too, which are a quarter of a turn each.
        const auto fromFirst{static_cast<float>(ring) - static_cast<float>(EndRings)};
        const auto segment{std::clamp(fromFirst, 0.f, static_cast<float>(rope.Segments))};
        const auto along{segment * segmentLength / circumference + 0.25f * (fromFirst - segment) / static_cast<float>(EndRings)};
        for (uint32_t vertex{0}; vertex < RingVertices; ++vertex) {
            coords.emplace_back(static_cast<float>(vertex) / static_cast<float>(VE::RopeTube::Sides), along);
        }
    }
    return coords;
}

std::vector<uint32_t> MakeTubeTriangles(const uint32_t ringCount) {
    std::vector<uint32_t> indices{};
    indices.reserve((ringCount - 1) * VE::RopeTube::Sides * 6);
    for (uint32_t ring{0}; ring + 1 < ringCount; ++ring) {
        for (uint32_t side{0}; side < VE::RopeTube::Sides; ++side) {
            const auto corner{ring * RingVertices + side};
            // At a tip a side is a single triangle: the other one would have two vertices there.
            if (ring > 0) {
                indices.insert(indices.end(), {corner, corner + 1, corner + RingVertices});
            }
            if (ring + 2 < ringCount) {
                indices.insert(indices.end(), {corner + 1, corner + RingVertices + 1, corner + RingVertices});
            }
        }
    }
    return indices;
}

}

namespace VE::ParticleSurfaces {

#pragma region Cloth

uint32_t CountParticles(const Cloth& cloth) {
    return (cloth.Segments.x + 1) * (cloth.Segments.y + 1);
}

uint32_t CountVertices(const Cloth& cloth) {
    return CountParticles(cloth);
}

RawMeshData MakeMesh(const Cloth& cloth) {
    return MeshShapes::MakeGrid(cloth.Size * 0.5f, cloth.Segments);
}

MaterialAsset MakeLook(const Cloth&) {
    // A light grey that shines a little.
    return {.ColorDiffuse = {0.6f, 0.6f, 0.6f, 1.f}, .ColorSpecular = glm::vec3{0.01f}, .IsTwoSided = true};
}

void MoveVertices(const Cloth& cloth, const std::span<const glm::vec3> particles, const float, const std::span<glm::vec3> vertices,
                  const std::span<glm::vec3> normals) {
    std::ranges::copy(particles, vertices.begin());
    // The direction that the rows and the columns turn around at each vertex, which is +Y for a grid that lies flat as it is made.
    const auto columns{cloth.Segments.x + 1};
    const auto rows{cloth.Segments.y + 1};
    for (uint32_t row{0}; row < rows; ++row) {
        for (uint32_t column{0}; column < columns; ++column) {
            // From the vertex before to the one after, or from the vertex itself where there is none.
            const auto alongX{particles[row * columns + std::min(column + 1, columns - 1)] - particles[row * columns + (column > 0 ? column - 1 : 0)]};
            const auto alongZ{particles[std::min(row + 1, rows - 1) * columns + column] - particles[(row > 0 ? row - 1 : 0) * columns + column]};
            const auto normal{glm::cross(alongZ, alongX)};
            const auto length{glm::length(normal)};
            // Folded onto itself there: no direction is better than another.
            normals[row * columns + column] = length > 0.f ? normal / length : glm::vec3{0.f, 1.f, 0.f};
        }
    }
}

#pragma endregion

#pragma region Rope

uint32_t CountParticles(const Rope& rope) {
    return rope.Segments + 1;
}

uint32_t CountVertices(const Rope& rope) {
    return CountRings(rope) * RingVertices;
}

float FindDrawnRadius(const Rope& rope) {
    return std::max(rope.Radius, VE::RopeTube::LeastRadius);
}

RawMeshData MakeMesh(const Rope& rope) {
    std::vector<glm::vec3> particles{};
    particles.reserve(CountParticles(rope));
    for (uint32_t i{0}; i < CountParticles(rope); ++i) {
        particles.emplace_back(rope.Length * static_cast<float>(i) / static_cast<float>(rope.Segments), 0.f, 0.f);
    }
    RawMeshData mesh{.Vertices = std::vector<glm::vec3>(CountVertices(rope)),
                     .Indices = MakeTubeTriangles(CountRings(rope)),
                     .TextureCoords = MakeTubeCoords(rope),
                     .Normals = std::vector<glm::vec3>(CountVertices(rope))};
    MoveVertices(rope, particles, 1.f, mesh.Vertices, mesh.Normals);
    return mesh;
}

MaterialAsset MakeLook(const Rope&) {
    // The color of hemp.
    return {.ColorDiffuse = {0.42f, 0.29f, 0.15f, 1.f}, .ColorSpecular = glm::vec3{0.01f}};
}

void MoveVertices(const Rope& rope, const std::span<const glm::vec3> particles, const float metersToMesh, const std::span<glm::vec3> vertices,
                  const std::span<glm::vec3> normals) {
    const auto radius{FindDrawnRadius(rope) * metersToMesh};
    uint32_t written{0};
    const auto addRing{[&](const Ring& ring) {
        WriteRing(ring, radius, vertices.subspan(written, RingVertices), normals.subspan(written, RingVertices));
        written += RingVertices;
    }};

    // Each ring begins as near as it can to where the one before does, or the sides of the tube would turn around it. As the shader of the
    // effects, RopeVertices.glsl.
    const auto last{particles.size() - 1};
    Ring ring{.Tangent = {1.f, 0.f, 0.f}};
    for (auto i{0uz}; i <= last; ++i) {
        const auto along{particles[std::min(i + 1, last)] - particles[std::max(i, 1uz) - 1]};
        const auto length{glm::length(along)};
        // Folded onto itself there: it goes on as before.
        ring.Tangent = length > 0.f ? along / length : ring.Tangent;
        ring.Normal = CarryAlong(ring.Normal, ring.Tangent);
        ring.Center = particles[i];
        for (auto left{EndRings}; i == 0 && left > 0; --left) {
            addRing({.Center = ring.Center, .Tangent = ring.Tangent, .Normal = ring.Normal, .Tilt = -FindTilt(left)});
        }
        addRing(ring);
        for (uint32_t end{1}; i == last && end <= EndRings; ++end) {
            addRing({.Center = ring.Center, .Tangent = ring.Tangent, .Normal = ring.Normal, .Tilt = FindTilt(end)});
        }
    }
}

#pragma endregion

}
