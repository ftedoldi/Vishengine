#pragma once

#include <glm/vec3.hpp>

/**
 * \brief The colors that the culling view gives to the meshes, from 0 to 1.
 */
namespace VE::Culling {

/**
 * \brief The color of a mesh that the shown view draws.
 */
constexpr glm::vec3 KeptColor{0.1f, 0.9f, 0.2f};

/**
 * \brief The color of a mesh that the shown view leaves out: it is outside its frustum, or hidden.
 */
constexpr glm::vec3 CulledColor{0.9f, 0.1f, 0.1f};

}
