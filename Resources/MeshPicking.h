#pragma once

#include "Coordinates/Transform.h"
#include "Core/Raycaster.h"

#include <glm/glm.hpp>

#include <optional>

/**
 * \brief Asks which mesh is drawn in a pixel of a view.
 */
struct PickRequest {
    /**
     * \brief From the world to the view, as it was drawn: the camera may have moved by the time of the answer.
     */
    Transform ViewTransform{};

    /**
     * \brief The projection of the view, as it was drawn.
     */
    glm::mat4 ProjectionMatrix{1.f};

    /**
     * \brief The center of the pixel, in normalized device coordinates: from -1 to 1, with y up.
     */
    glm::vec2 Position{};

    /**
     * \brief The size of the view, in pixels.
     */
    glm::vec2 ViewportSize{1.f};
};

/**
 * \brief The answer to a request.
 */
struct PickResult {
    /**
     * \brief Where the mesh is seen, with the entity of the node that owns it. Nothing when no mesh is there.
     */
    std::optional<RaycastHit> Hit{};
};

/**
 * \brief Whoever needs to know which mesh is in a pixel sets the request, later finds the result in its place, and
 *  takes it. There is one at a time: a new request replaces the previous one.
 */
struct MeshPicking {
    std::optional<PickRequest> Request{};
    std::optional<PickResult> Result{};
};
