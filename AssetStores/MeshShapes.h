#pragma once

#include "AssetStores/MeshStore.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>

/**
 * \brief The geometry of simple shapes centered on the origin. A shape is added to a store once, for all the entities
 *  that look like it. Its front is outside, and its texture coordinates start at the top left.
 */
namespace MeshShapes {

#pragma region Shapes

/**
 * \brief Makes a box with flat faces.
 * \param halfExtents Half the size of the box along each axis.
 * \return The geometry of the box, with 4 vertices for each face.
 */
[[nodiscard]] RawMeshData MakeBox(glm::vec3 halfExtents);

/**
 * \brief Makes a sphere with smooth normals, whose poles are on the Y axis.
 * \param radius The radius of the sphere.
 * \param segments How many slices it has around the Y axis, at least 3.
 * \param rings How many rows it has from a pole to the other, at least 2.
 * \return The geometry of the sphere.
 */
[[nodiscard]] RawMeshData MakeSphere(float radius, uint32_t segments = 32, uint32_t rings = 16);

/**
 * \brief Makes a rectangle on the XZ plane that faces +Y, like a floor.
 * \param halfSize Half the size of the rectangle, along X and along Z.
 * \return The geometry of the rectangle.
 */
[[nodiscard]] RawMeshData MakePlane(glm::vec2 halfSize);

/**
 * \brief Makes the same rectangle as MakePlane() divided into squares: a surface that can bend, such as a cloth. Its
 *  texture coordinates go from 0 to 1 along X and along Z.
 * \param halfSize Half the size of the rectangle, along X and along Z.
 * \param segments How many squares there are along X and along Z, at least 1 by 1.
 * \return The geometry, row after row along Z, each row along X: vertex (column, row) is row * (segments.x + 1) +
 *  column.
 */
[[nodiscard]] RawMeshData MakeGrid(glm::vec2 halfSize, glm::uvec2 segments);

#pragma endregion

}
