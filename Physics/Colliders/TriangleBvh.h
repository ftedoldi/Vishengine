#pragma once

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// A node of a TriangleBvh, two vec4 for the shaders. A leaf has Count triangles from First. Otherwise Count is 0, the left child
// is the next node and the right one is at First.
struct BvhNode {
    glm::vec3 Lower{};
    float First{};
    glm::vec3 Upper{};
    float Count{};
};

static_assert(sizeof(BvhNode) == 32, "two vec4 for the shaders");

// The point of a surface that is the nearest to a point: see TriangleBvh::FindClosest().
struct SurfacePoint {
    glm::vec3 Point{};

    // Of the triangle it is on.
    glm::vec3 Normal{};

    float Distance{};
};

// The triangles of a mesh in a bounding volume hierarchy, to find the nearest point of its surface. Laid out as
// ParticleColliders.glsl reads it. See Docs/Physics.md.
class TriangleBvh {
public:
    // The triangles that a leaf has at the most.
    static constexpr uint32_t LeafSize{4};

    TriangleBvh() = default;

    // indices: three for each triangle, of its vertices. The triangles without an area are left out.
    TriangleBvh(std::span<const glm::vec3> vertices, std::span<const uint32_t> indices);

    // Nothing when the mesh has no triangle nearer than maxDistance.
    [[nodiscard]] std::optional<SurfacePoint> FindClosest(glm::vec3 point, float maxDistance) const;

#pragma region Getters

    // The first one is the root. None for a mesh without triangles.
    [[nodiscard]] std::span<const BvhNode> GetNodes() const;

    // Three for each triangle, in the order of the leaves: xyz, and a w that nothing reads.
    [[nodiscard]] std::span<const glm::vec4> GetVertices() const;

    [[nodiscard]] uint32_t GetTriangleCount() const;

    // The box of all its triangles.
    [[nodiscard]] glm::vec3 GetLower() const;

    [[nodiscard]] glm::vec3 GetUpper() const;

#pragma endregion

private:
    std::vector<BvhNode> _nodes{};

    std::vector<glm::vec4> _vertices{};
};
