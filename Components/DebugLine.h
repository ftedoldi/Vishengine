#pragma once

#include <glm/vec3.hpp>

// A line in world space, drawn in the views with the DebugLines layer for as long as the component exists.
struct DebugLine {
    glm::vec3 Start{};
    glm::vec3 End{};
    glm::vec3 Color{0.f, 1.f, 0.f};
};
