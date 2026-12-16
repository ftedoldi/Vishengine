#pragma once

#include <glm/vec3.hpp>

/** @brief The colors of CullingOverlay, also for the legends that explain them. */
namespace VE::Culling {

/** @brief A mesh that the shown frustum keeps: it is drawn. */
constexpr glm::vec3 KeptColor{0.1f, 0.9f, 0.2f};

/** @brief A mesh that the shown frustum culls: it is not drawn. */
constexpr glm::vec3 CulledColor{0.9f, 0.1f, 0.1f};

}
