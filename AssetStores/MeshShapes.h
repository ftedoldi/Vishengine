#pragma once

#include "AssetStores/MeshStore.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>

// The geometry of simple shapes centered on the origin, to be added to MeshStore once and shared by all the entities that
// look like them. Seen from outside, the triangles are counterclockwise: the side that the pipelines draw.
// The texture coordinates have their origin at the top left, like the ones of the loaded models.
namespace MeshShapes {

#pragma region Shapes

// Flat faces: 4 vertices for each of them, so that each has its own normal.
[[nodiscard]] RawMeshData MakeBox(glm::vec3 halfExtents);

// Smooth normals. segments: slices around Y, at least 3. rings: rows from the top to the bottom pole, at least 2.
[[nodiscard]] RawMeshData MakeSphere(float radius, uint32_t segments = 32, uint32_t rings = 16);

// A rectangle on the XZ plane that faces +Y, like a floor. halfSize is along X and Z.
[[nodiscard]] RawMeshData MakePlane(glm::vec2 halfSize);

// The same rectangle, divided into segments.x by segments.y squares (at least 1 by 1) of two triangles each: a surface that can
// bend, e.g. a cloth. The vertices are row after row along Z, each row along X: vertex (column, row) is row * (segments.x + 1) + column.
// The texture coordinates go from 0 to 1 along X and along Z.
[[nodiscard]] RawMeshData MakeGrid(glm::vec2 halfSize, glm::uvec2 segments);

#pragma endregion

}
