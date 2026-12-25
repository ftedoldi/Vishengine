#pragma once

#include "glm/glm.hpp"

/**
 * \brief How what is seen from an entity is projected, for a camera or for a light. It follows their settings.
 */
struct Projection {
    /**
     * \brief From the space of the entity to clip space, whose depth goes as VE::DepthRange says.
     */
    glm::mat4 Matrix{};
};