#pragma once

#include "glm/glm.hpp"

/**
 * \brief A plane that divides space in two. A point is on the side of the normal when dot(Normal, point) + Distance is
 *  more than 0.
 */
struct Plane {
  /**
   * \brief The direction that the plane faces, of length 1.
   */
  glm::vec3 Normal{};

  /**
   * \brief How far the origin is from the plane, negative when it is behind it.
   */
  float Distance{};

};