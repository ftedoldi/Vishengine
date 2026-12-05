#include "TriangleBvh.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <limits>

namespace {

// How deep the search goes: a tree of 2^32 leaves split in halves. Deeper nodes are not searched. The same as MeshStackSize of
// ParticleColliders.glsl.
constexpr uint32_t StackSize{32};

struct Triangle {
    std::array<glm::vec3, 3> Corners{};
    glm::vec3 Center{};
};

// The point of triangle abc that is the nearest to point: in the region of one of its corners, of one of its sides, or inside it
// (Ericson, "Real-Time Collision Detection", 5.1.5). The same steps as ClosestPointOnTriangle() of ParticleColliders.glsl.
glm::vec3 FindClosestPointOnTriangle(const glm::vec3 point, const glm::vec3 a, const glm::vec3 b, const glm::vec3 c) {
    const auto ab{b - a};
    const auto ac{c - a};
    const auto ap{point - a};
    const auto d1{glm::dot(ab, ap)};
    const auto d2{glm::dot(ac, ap)};
    if (d1 <= 0.f && d2 <= 0.f) {
        return a;
    }
    const auto bp{point - b};
    const auto d3{glm::dot(ab, bp)};
    const auto d4{glm::dot(ac, bp)};
    if (d3 >= 0.f && d4 <= d3) {
        return b;
    }
    const auto vc{d1 * d4 - d3 * d2};
    if (vc <= 0.f && d1 >= 0.f && d3 <= 0.f) {
        return a + ab * (d1 / (d1 - d3));
    }
    const auto cp{point - c};
    const auto d5{glm::dot(ab, cp)};
    const auto d6{glm::dot(ac, cp)};
    if (d6 >= 0.f && d5 <= d6) {
        return c;
    }
    const auto vb{d5 * d2 - d1 * d6};
    if (vb <= 0.f && d2 >= 0.f && d6 <= 0.f) {
        return a + ac * (d2 / (d2 - d6));
    }
    const auto va{d3 * d6 - d5 * d4};
    if (va <= 0.f && d4 - d3 >= 0.f && d5 - d6 >= 0.f) {
        return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
    }
    const auto denominator{1.f / (va + vb + vc)};
    return a + ab * (vb * denominator) + ac * (vc * denominator);
}

// How far from a box a point is, squared: 0 inside it.
float FindSquaredDistanceToBox(const glm::vec3 point, const glm::vec3 lower, const glm::vec3 upper) {
    const auto outside{glm::max(glm::max(lower - point, point - upper), 0.f)};
    return glm::dot(outside, outside);
}

}

TriangleBvh::TriangleBvh(const std::span<const glm::vec3> vertices, const std::span<const uint32_t> indices) {
    std::vector<Triangle> triangles{};
    triangles.reserve(indices.size() / 3);
    for (auto i{0uz}; i + 2 < indices.size(); i += 3) {
        const std::array corners{vertices[indices[i]], vertices[indices[i + 1]], vertices[indices[i + 2]]};
        // An assigned 0, or one that rounding made: no surface, and no normal.
        if (glm::length(glm::cross(corners[1] - corners[0], corners[2] - corners[0])) > 0.f) {
            triangles.push_back({.Corners = corners, .Center = (corners[0] + corners[1] + corners[2]) / 3.f});
        }
    }
    if (triangles.empty()) {
        return;
    }

    // Each node takes a range of the triangles, which its children split in two: the ranges of the leaves are in order.
    // (The nodes through a reference: GCC 15.2 crashes on a lambda with an explicit object that uses a member.)
    auto& nodes{_nodes};
    const auto build{[&nodes, &triangles](this const auto& self, const uint32_t first, const uint32_t count) -> void {
        glm::vec3 lower{std::numeric_limits<float>::max()};
        glm::vec3 upper{std::numeric_limits<float>::lowest()};
        glm::vec3 lowerCenter{lower};
        glm::vec3 upperCenter{upper};
        for (auto i{first}; i < first + count; ++i) {
            for (const auto corner : triangles[i].Corners) {
                lower = glm::min(lower, corner);
                upper = glm::max(upper, corner);
            }
            lowerCenter = glm::min(lowerCenter, triangles[i].Center);
            upperCenter = glm::max(upperCenter, triangles[i].Center);
        }
        const auto node{nodes.size()};
        nodes.push_back({.Lower = lower, .First = static_cast<float>(first), .Upper = upper, .Count = static_cast<float>(count)});
        if (count <= LeafSize) {
            return;
        }
        // In halves, by where their centers are along the longest side of the box of the centers.
        const auto size{upperCenter - lowerCenter};
        const auto axis{size.x > size.y ? (size.x > size.z ? 0 : 2) : (size.y > size.z ? 1 : 2)};
        const auto middle{first + count / 2};
        std::nth_element(triangles.begin() + first, triangles.begin() + middle, triangles.begin() + first + count,
                         [axis](const Triangle& one, const Triangle& other) { return one.Center[axis] < other.Center[axis]; });
        self(first, middle - first);
        nodes[node].First = static_cast<float>(nodes.size());
        nodes[node].Count = 0.f;
        self(middle, first + count - middle);
    }};
    build(0, static_cast<uint32_t>(triangles.size()));

    _vertices.reserve(triangles.size() * 3);
    for (const auto& triangle : triangles) {
        for (const auto corner : triangle.Corners) {
            _vertices.emplace_back(corner, 0.f);
        }
    }
}

std::optional<TriangleBvh::Closest> TriangleBvh::FindClosest(const glm::vec3 point, const float maxDistance) const {
    if (_nodes.empty()) {
        return std::nullopt;
    }
    auto nearestSquared{maxDistance * maxDistance};
    std::optional<Closest> closest{};
    std::array<uint32_t, StackSize> stack{};
    uint32_t stackSize{0};
    stack[stackSize++] = 0;
    while (stackSize > 0) {
        const auto index{stack[--stackSize]};
        const auto& node{_nodes[index]};
        if (FindSquaredDistanceToBox(point, node.Lower, node.Upper) >= nearestSquared) {
            continue;
        }
        if (node.Count > 0.f) {
            const auto first{static_cast<uint32_t>(node.First)};
            for (auto triangle{first}; triangle < first + static_cast<uint32_t>(node.Count); ++triangle) {
                const glm::vec3 a{_vertices[triangle * 3]};
                const glm::vec3 b{_vertices[triangle * 3 + 1]};
                const glm::vec3 c{_vertices[triangle * 3 + 2]};
                const auto onTriangle{FindClosestPointOnTriangle(point, a, b, c)};
                const auto offset{point - onTriangle};
                if (const auto squared{glm::dot(offset, offset)}; squared < nearestSquared) {
                    nearestSquared = squared;
                    closest = Closest{.Point = onTriangle, .Normal = glm::normalize(glm::cross(b - a, c - a)), .Distance = 0.f};
                }
            }
            continue;
        }
        // The nearer child last, so that it is searched first: the other one is then often skipped.
        const auto left{index + 1};
        const auto right{static_cast<uint32_t>(node.First)};
        const auto leftSquared{FindSquaredDistanceToBox(point, _nodes[left].Lower, _nodes[left].Upper)};
        const auto rightSquared{FindSquaredDistanceToBox(point, _nodes[right].Lower, _nodes[right].Upper)};
        if (stackSize + 2 > StackSize) {
            continue;
        }
        if (leftSquared < rightSquared) {
            stack[stackSize++] = right;
            stack[stackSize++] = left;
        } else {
            stack[stackSize++] = left;
            stack[stackSize++] = right;
        }
    }
    if (closest) {
        closest->Distance = glm::sqrt(nearestSquared);
    }
    return closest;
}

#pragma region Getters

std::span<const TriangleBvh::Node> TriangleBvh::GetNodes() const {
    return _nodes;
}

std::span<const glm::vec4> TriangleBvh::GetVertices() const {
    return _vertices;
}

uint32_t TriangleBvh::GetTriangleCount() const {
    return static_cast<uint32_t>(_vertices.size() / 3);
}

glm::vec3 TriangleBvh::GetLower() const {
    return _nodes.empty() ? glm::vec3{0.f} : _nodes.front().Lower;
}

glm::vec3 TriangleBvh::GetUpper() const {
    return _nodes.empty() ? glm::vec3{0.f} : _nodes.front().Upper;
}

#pragma endregion
