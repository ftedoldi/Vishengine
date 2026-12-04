#pragma once

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// The triangles of a mesh in a tree of boxes (a bounding volume hierarchy), to find the point of its surface that is the nearest to a
// point without looking at all of them: for the particles that collide with a mesh. Each node has the box of its triangles, and
// either two children or a few triangles; a search goes into the nearer child first, and skips the boxes that are further than the
// nearest point found so far.
// As the meshes of NVIDIA Warp (warp/native/bvh.cpp, mesh.h): split at the median of the longest side of the box, searched with a
// stack. The point of a triangle that is the nearest to a point is found as in C. Ericson, "Real-Time Collision Detection", 5.1.5.
// Made once, from a mesh that does not change shape: who moves the mesh as a whole moves the points into its space instead.
// The nodes and the vertices are kept as the shaders read them (ParticleColliders.glsl), which do the same search.
class TriangleBvh {
public:
    // Two vec4 for the shaders. A leaf has Count triangles, from the one at First. A node with children has a Count of 0: the left
    // one is the node after it, and the right one is the node at First.
    struct Node {
        glm::vec3 Lower{};
        float First{};
        glm::vec3 Upper{};
        float Count{};
    };

    // The point of the surface that is the nearest to a point.
    struct Closest {
        glm::vec3 Point{};

        // Of the triangle it is on, turned as its vertices are in order: one of them, where several meet.
        glm::vec3 Normal{};

        float Distance{};
    };

    // The triangles that a leaf has at the most.
    static constexpr uint32_t LeafSize{4};

    // How deep the search goes: a tree of 2^32 leaves split in halves. Deeper nodes are not searched.
    static constexpr uint32_t StackSize{32};

    TriangleBvh() = default;

    // indices: three for each triangle, of its vertices. The triangles without an area are left out.
    TriangleBvh(std::span<const glm::vec3> vertices, std::span<const uint32_t> indices);

    // Nothing when the mesh has no triangle nearer than maxDistance.
    [[nodiscard]] std::optional<Closest> FindClosest(glm::vec3 point, float maxDistance) const;

    // The first one is the root. None for a mesh without triangles.
    [[nodiscard]] std::span<const Node> GetNodes() const { return _nodes; }

    // Three for each triangle, in the order of the leaves: xyz, and a w that nothing reads.
    [[nodiscard]] std::span<const glm::vec4> GetVertices() const { return _vertices; }

    [[nodiscard]] uint32_t GetTriangleCount() const { return static_cast<uint32_t>(_vertices.size() / 3); }

    // The box of all its triangles.
    [[nodiscard]] glm::vec3 GetLower() const { return _nodes.empty() ? glm::vec3{0.f} : _nodes.front().Lower; }

    [[nodiscard]] glm::vec3 GetUpper() const { return _nodes.empty() ? glm::vec3{0.f} : _nodes.front().Upper; }

private:
    std::vector<Node> _nodes{};

    std::vector<glm::vec4> _vertices{};
};

static_assert(sizeof(TriangleBvh::Node) == 32, "two vec4 for the shaders");
