#pragma once

#include "AssetStores/MaterialAsset.h"
#include "AssetStores/MeshStore.h"
#include "Components/Physics/Cloth.h"
#include "Components/Physics/Rope.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>

/**
 * \brief The surfaces that draw the objects made of particles: the one that a cloth is, and a tube around a rope.
 */
namespace VE::ParticleSurfaces {

#pragma region Cloth

/**
 * \brief Tells how many particles a cloth is made of.
 * \param cloth The description of the cloth.
 * \return The number of particles.
 */
[[nodiscard]] uint32_t CountParticles(const Cloth& cloth);

/**
 * \brief Tells how many vertices the mesh of a cloth has.
 * \param cloth The description of the cloth.
 * \return The number of vertices: as many as its particles.
 */
[[nodiscard]] uint32_t CountVertices(const Cloth& cloth);

/**
 * \brief Makes the mesh of a cloth at rest, with a vertex for each particle.
 * \param cloth The description of the cloth.
 * \return The geometry of the mesh.
 */
[[nodiscard]] RawMeshData MakeMesh(const Cloth& cloth);

/**
 * \brief Tells what a cloth looks like.
 * \param cloth The description of the cloth.
 * \return The material, seen from both sides.
 */
[[nodiscard]] MaterialAsset MakeLook(const Cloth& cloth);

/**
 * \brief Finds where the vertices of the mesh of a cloth are.
 * \param cloth The description of the cloth.
 * \param particles Where its particles are, in the space of the mesh.
 * \param metersToMesh How long a meter is in the space of the mesh. Not used.
 * \param vertices Gets the positions of the vertices, as many as the mesh has.
 * \param normals Gets the normals of the vertices, as many as the mesh has.
 */
void MoveVertices(const Cloth& cloth, std::span<const glm::vec3> particles, float metersToMesh, std::span<glm::vec3> vertices, std::span<glm::vec3> normals);

#pragma endregion

#pragma region Rope

/**
 * \brief Tells how many particles a rope is made of.
 * \param rope The description of the rope.
 * \return The number of particles.
 */
[[nodiscard]] uint32_t CountParticles(const Rope& rope);

/**
 * \brief Tells how many vertices the tube around a rope has.
 * \param rope The description of the rope.
 * \return The number of vertices.
 */
[[nodiscard]] uint32_t CountVertices(const Rope& rope);

/**
 * \brief Tells how thick the tube that draws a rope is.
 * \param rope The description of the rope.
 * \return Half the thickness, in meters: more than 0 also for a rope without thickness.
 */
[[nodiscard]] float FindDrawnRadius(const Rope& rope);

/**
 * \brief Makes the mesh of a straight rope: a closed tube with round ends, whose texture coordinates go once around it,
 *  and along it as far for the same length.
 * \param rope The description of the rope.
 * \return The geometry of the mesh, ring after ring from the end at the entity: see RopeConstants.h.
 */
[[nodiscard]] RawMeshData MakeMesh(const Rope& rope);

/**
 * \brief Tells what a rope looks like.
 * \param rope The description of the rope.
 * \return The material.
 */
[[nodiscard]] MaterialAsset MakeLook(const Rope& rope);

/**
 * \brief Finds where the vertices of the tube around a rope are.
 * \param rope The description of the rope.
 * \param particles Where its particles are, in the space of the mesh.
 * \param metersToMesh How long a meter is in the space of the mesh.
 * \param vertices Gets the positions of the vertices, as many as the mesh has.
 * \param normals Gets the normals of the vertices, as many as the mesh has.
 */
void MoveVertices(const Rope& rope, std::span<const glm::vec3> particles, float metersToMesh, std::span<glm::vec3> vertices, std::span<glm::vec3> normals);

#pragma endregion

}
