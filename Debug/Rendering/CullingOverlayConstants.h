#pragma once

#include <glm/vec3.hpp>

/**
 * \brief The colors that the culling view gives to the meshes, from 0 to 1.
 */
namespace VE::Culling {

/**
 * \brief The color of a mesh that the shown frustum keeps: it is drawn.
 */
constexpr glm::vec3 KeptColor{0.1f, 0.9f, 0.2f};

/**
 * \brief The color of a mesh that the shown frustum leaves out: it is not drawn.
 */
constexpr glm::vec3 CulledColor{0.9f, 0.1f, 0.1f};

}
