#include "MeshShapes.h"

#include <glm/ext/scalar_constants.hpp>
#include <glm/geometric.hpp>

#include <array>
#include <cassert>
#include <cmath>

namespace {

// Adds a rectangle that faces normal: right and up, seen from the side normal points to, are the directions of its sides. The three
// directions are axes, each of them on a different one, and right x up = normal. halfExtents scales the result on each axis.
void AddFace(RawMeshData& mesh, const glm::vec3 normal, const glm::vec3 right, const glm::vec3 up, const glm::vec3 halfExtents) {
    const auto first{static_cast<uint32_t>(mesh.Vertices.size())};
    // Bottom left, bottom right, top right, top left.
    constexpr std::array corners{glm::vec2{-1.f, -1.f}, glm::vec2{1.f, -1.f}, glm::vec2{1.f, 1.f}, glm::vec2{-1.f, 1.f}};
    for (const auto corner : corners) {
        mesh.Vertices.push_back((normal + right * corner.x + up * corner.y) * halfExtents);
        mesh.Normals.push_back(normal);
        mesh.TextureCoords.emplace_back((corner.x + 1.f) * 0.5f, (1.f - corner.y) * 0.5f);
    }
    for (const auto index : {0u, 1u, 2u, 0u, 2u, 3u}) {
        mesh.Indices.push_back(first + index);
    }
}

}

namespace MeshShapes {

#pragma region Shapes

RawMeshData MakeBox(const glm::vec3 halfExtents) {
    RawMeshData mesh{};
    AddFace(mesh, {1.f, 0.f, 0.f}, {0.f, 0.f, -1.f}, {0.f, 1.f, 0.f}, halfExtents);
    AddFace(mesh, {-1.f, 0.f, 0.f}, {0.f, 0.f, 1.f}, {0.f, 1.f, 0.f}, halfExtents);
    AddFace(mesh, {0.f, 1.f, 0.f}, {1.f, 0.f, 0.f}, {0.f, 0.f, -1.f}, halfExtents);
    AddFace(mesh, {0.f, -1.f, 0.f}, {1.f, 0.f, 0.f}, {0.f, 0.f, 1.f}, halfExtents);
    AddFace(mesh, {0.f, 0.f, 1.f}, {1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, halfExtents);
    AddFace(mesh, {0.f, 0.f, -1.f}, {-1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, halfExtents);
    return mesh;
}

RawMeshData MakeSphere(const float radius, const uint32_t segments, const uint32_t rings) {
    assert(segments >= 3 && rings >= 2);
    RawMeshData mesh{};

    // A grid of (rings + 1) x (segments + 1) vertices: the poles and the seam are repeated, with different texture coordinates.
    for (uint32_t ring{0}; ring <= rings; ++ring) {
        // From the top pole.
        const auto polar{glm::pi<float>() * static_cast<float>(ring) / static_cast<float>(rings)};
        for (uint32_t segment{0}; segment <= segments; ++segment) {
            // From +Z towards +X.
            const auto azimuth{2.f * glm::pi<float>() * static_cast<float>(segment) / static_cast<float>(segments)};
            const glm::vec3 direction{std::sin(polar) * std::sin(azimuth), std::cos(polar), std::sin(polar) * std::cos(azimuth)};
            mesh.Vertices.push_back(direction * radius);
            mesh.Normals.push_back(direction);
            mesh.TextureCoords.emplace_back(static_cast<float>(segment) / static_cast<float>(segments), static_cast<float>(ring) / static_cast<float>(rings));
        }
    }

    // Seen from outside, a cell of the grid has topLeft at (ring, segment), and the ring below and the next segment to its bottom and
    // right. Next to the poles a cell is a single triangle: the other one would have two vertices on the pole.
    const auto vertexAt{[segments](const uint32_t ring, const uint32_t segment) { return ring * (segments + 1) + segment; }};
    for (uint32_t ring{0}; ring < rings; ++ring) {
        for (uint32_t segment{0}; segment < segments; ++segment) {
            const auto topLeft{vertexAt(ring, segment)};
            const auto bottomLeft{vertexAt(ring + 1, segment)};
            const auto bottomRight{vertexAt(ring + 1, segment + 1)};
            const auto topRight{vertexAt(ring, segment + 1)};
            if (ring != rings - 1) {
                mesh.Indices.insert(mesh.Indices.end(), {topLeft, bottomLeft, bottomRight});
            }
            if (ring != 0) {
                mesh.Indices.insert(mesh.Indices.end(), {topLeft, bottomRight, topRight});
            }
        }
    }
    return mesh;
}

RawMeshData MakePlane(const glm::vec2 halfSize) {
    RawMeshData mesh{};
    // A face of a box with no height: on y = 0.
    AddFace(mesh, {0.f, 1.f, 0.f}, {1.f, 0.f, 0.f}, {0.f, 0.f, -1.f}, {halfSize.x, 0.f, halfSize.y});
    return mesh;
}

RawMeshData MakeGrid(const glm::vec2 halfSize, const glm::uvec2 segments) {
    assert(segments.x > 0 && segments.y > 0);
    const auto columns{segments.x + 1};
    const auto rows{segments.y + 1};
    RawMeshData mesh{};
    mesh.Vertices.reserve(columns * rows);
    mesh.TextureCoords.reserve(columns * rows);
    mesh.Indices.reserve(segments.x * segments.y * 6);
    for (uint32_t row{0}; row < rows; ++row) {
        for (uint32_t column{0}; column < columns; ++column) {
            const glm::vec2 coords{static_cast<float>(column) / static_cast<float>(segments.x),
                                   static_cast<float>(row) / static_cast<float>(segments.y)};
            mesh.Vertices.emplace_back((coords.x * 2.f - 1.f) * halfSize.x, 0.f, (coords.y * 2.f - 1.f) * halfSize.y);
            mesh.TextureCoords.push_back(coords);
        }
    }
    mesh.Normals.assign(mesh.Vertices.size(), glm::vec3{0.f, 1.f, 0.f});
    for (uint32_t row{0}; row < segments.y; ++row) {
        for (uint32_t column{0}; column < segments.x; ++column) {
            const auto corner{row * columns + column};
            // Counterclockwise seen from +Y: this corner, the one after it along Z, the one after it along X; then the other half.
            for (const auto index : {corner, corner + columns, corner + 1, corner + 1, corner + columns, corner + columns + 1}) {
                mesh.Indices.push_back(index);
            }
        }
    }
    return mesh;
}

#pragma endregion

}
