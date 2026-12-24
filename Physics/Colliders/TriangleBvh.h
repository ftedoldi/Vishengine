#pragma once

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

/**
 * \brief A box with some triangles of a mesh. A leaf has Count of them from First. Any other node has a Count of 0 and
 *  two children: the next node, and the one at First.
 */
struct BvhNode {
    glm::vec3 Lower{};
    float First{};
    glm::vec3 Upper{};
    float Count{};
};

static_assert(sizeof(BvhNode) == 32, "two vec4 for the shaders");

/**
 * \brief The point of a mesh that is the nearest to another point, in the space of the mesh.
 */
struct SurfacePoint {
    glm::vec3 Point{};

    /**
     * \brief The normal of the triangle that the point is on, of length 1. It is on the side that sees its corners go
     *  counterclockwise.
     */
    glm::vec3 Normal{};

    /**
     * \brief How far apart the two points are.
     */
    float Distance{};
};

/**
 * \brief The triangles of a mesh that does not change shape, ready to find the point of them that is the nearest to
 *  another. See Docs/Physics.md.
 */
class TriangleBvh {
public:
    TriangleBvh() = default;

    /**
     * \brief Makes it from the triangles of a mesh. The ones without an area are left out.
     * \param vertices The positions of the vertices, in the space of the mesh.
     * \param indices Three for each triangle, of its vertices.
     */
    TriangleBvh(std::span<const glm::vec3> vertices, std::span<const uint32_t> indices);

    /**
     * \brief Finds the point of the triangles that is the nearest to another point.
     * \param point The point to be near to, in the space of the scaled mesh.
     * \param maxDistance How far to look, in the same units.
     * \param scale How large the mesh is along each axis, more than 0.
     * \return The nearest point, or nothing when no triangle is nearer than that.
     */
    [[nodiscard]] std::optional<SurfacePoint> FindClosest(glm::vec3 point, float maxDistance, glm::vec3 scale = glm::vec3{1.f}) const;

#pragma region Getters

    /**
     * \brief Gives the boxes that the triangles are in.
     * \return The nodes: the first one has all the triangles. None for a mesh without triangles.
     */
    [[nodiscard]] std::span<const BvhNode> GetNodes() const;

    /**
     * \brief Gives the corners of the triangles, in the order in which the nodes count them.
     * \return Three for each triangle: the position in xyz, and a w that means nothing.
     */
    [[nodiscard]] std::span<const glm::vec4> GetVertices() const;

    /**
     * \brief Tells how many triangles there are.
     * \return The number of the triangles that have an area.
     */
    [[nodiscard]] uint32_t GetTriangleCount() const;

    /**
     * \brief Tells where the box of all the triangles begins.
     * \return The corner with the smallest coordinates, in the space of the mesh. The origin when there are no
     *  triangles.
     */
    [[nodiscard]] glm::vec3 GetLower() const;

    /**
     * \brief Tells where the box of all the triangles ends.
     * \return The corner with the largest coordinates, in the space of the mesh. The origin when there are no
     *  triangles.
     */
    [[nodiscard]] glm::vec3 GetUpper() const;

#pragma endregion

private:
    std::vector<BvhNode> _nodes{};

    std::vector<glm::vec4> _vertices{};
};
