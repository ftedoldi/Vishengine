#include "TriangleBvh.h"

#include "Math/Geometry.h"
#include "Shaders/GlslShaders/Particles/ColliderConstants.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <limits>

namespace {

struct Triangle {
    std::array<glm::vec3, 3> Corners{};
    glm::vec3 Center{};
};

// Each node takes a range of the triangles, which its children split in two: the ranges of the leaves are in order.
void BuildNodes(std::vector<BvhNode>& nodes, std::vector<Triangle>& triangles, const uint32_t first, const uint32_t count) {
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
    if (count <= VE::Collider::BvhLeafSize) {
        return;
    }
    // In halves, by where their centers are along the longest side of the box of the centers.
    const auto axis{Math::FindLargestComponent(upperCenter - lowerCenter)};
    const auto middle{first + count / 2};
    std::nth_element(triangles.begin() + first, triangles.begin() + middle, triangles.begin() + first + count,
                     [axis](const Triangle& one, const Triangle& other) { return one.Center[axis] < other.Center[axis]; });
    BuildNodes(nodes, triangles, first, middle - first);
    nodes[node].First = static_cast<float>(nodes.size());
    nodes[node].Count = 0.f;
    BuildNodes(nodes, triangles, middle, first + count - middle);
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

    BuildNodes(_nodes, triangles, 0, static_cast<uint32_t>(triangles.size()));

    _vertices.reserve(triangles.size() * 3);
    for (const auto& triangle : triangles) {
        for (const auto corner : triangle.Corners) {
            _vertices.emplace_back(corner, 0.f);
        }
    }
}

std::optional<SurfacePoint> TriangleBvh::FindClosest(const glm::vec3 point, const float maxDistance, const glm::vec3 scale) const {
    if (_nodes.empty()) {
        return std::nullopt;
    }
    const auto findSquaredDistance{[&](const BvhNode& node) { return Math::FindSquaredDistanceToBox(point, node.Lower * scale, node.Upper * scale); }};
    auto nearestSquared{maxDistance * maxDistance};
    std::optional<SurfacePoint> closest{};
    std::array<uint32_t, VE::Collider::BvhStackSize> stack{};
    uint32_t stackSize{0};
    stack[stackSize++] = 0;
    while (stackSize > 0) {
        const auto index{stack[--stackSize]};
        const auto& node{_nodes[index]};
        if (findSquaredDistance(node) >= nearestSquared) {
            continue;
        }
        if (node.Count > 0.f) {
            const auto first{static_cast<uint32_t>(node.First)};
            for (auto triangle{first}; triangle < first + static_cast<uint32_t>(node.Count); ++triangle) {
                const glm::vec3 a{glm::vec3{_vertices[triangle * 3]} * scale};
                const glm::vec3 b{glm::vec3{_vertices[triangle * 3 + 1]} * scale};
                const glm::vec3 c{glm::vec3{_vertices[triangle * 3 + 2]} * scale};
                const auto onTriangle{Math::FindClosestPointOnTriangle(point, a, b, c)};
                const auto offset{point - onTriangle};
                if (const auto squared{glm::dot(offset, offset)}; squared < nearestSquared) {
                    // One that the scale leaves without area has no normal: the others around it have its points.
                    const auto normal{glm::cross(b - a, c - a)};
                    if (normal == glm::vec3{0.f}) {
                        continue;
                    }
                    nearestSquared = squared;
                    closest = SurfacePoint{.Point = onTriangle, .Normal = glm::normalize(normal), .Distance = 0.f};
                }
            }
            continue;
        }
        // The nearer child last, so that it is searched first: the other one is then often skipped.
        const auto left{index + 1};
        const auto right{static_cast<uint32_t>(node.First)};
        const auto leftSquared{findSquaredDistance(_nodes[left])};
        const auto rightSquared{findSquaredDistance(_nodes[right])};
        if (stackSize + 2 > VE::Collider::BvhStackSize) {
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

std::span<const BvhNode> TriangleBvh::GetNodes() const {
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
