#pragma once

#include "Coordinates/Transform.h"
#include "Core/Raycaster.h"

#include <glm/glm.hpp>

#include <optional>

// Asks which mesh is drawn in a pixel of a view.
struct PickRequest {
    // The view, as it was drawn: the camera may have moved by the time of the answer.
    Transform ViewTransform{};
    glm::mat4 ProjectionMatrix{1.f};

    // In normalized device coordinates.
    glm::vec2 Position{};

    // In pixels.
    glm::vec2 ViewportSize{1.f};
};

// The answer to a PickRequest: nothing, or the node that owns the mesh.
struct PickResult {
    std::optional<RaycastHit> Hit{};
};

// Whoever needs to know which mesh is in a pixel sets the request, and MeshPickSystem replaces it with the result in its next update.
// There is one at a time: a new request replaces the previous one, and whoever made the request takes the result.
struct MeshPicking {
    std::optional<PickRequest> Request{};
    std::optional<PickResult> Result{};
};
