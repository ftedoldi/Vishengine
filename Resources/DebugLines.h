#pragma once

#include <glm/vec3.hpp>

#include <vector>

// Lines in world space, drawn in the views with the DebugLines layer. Whoever wants one adds it, says how long it lasts, and can
// forget about it: DebugPassSystem removes it when its time is over.
struct DebugLines {
    struct Line {
        glm::vec3 Start{};
        glm::vec3 End{};
        glm::vec3 Color{};
        float RemainingSeconds{};
    };

    std::vector<Line> Lines{};

    // Drawn at least once: with a duration of 0, for a single frame.
    void Add(const glm::vec3 start, const glm::vec3 end, const glm::vec3 color, const float durationSeconds = 0.f) {
        Lines.push_back({start, end, color, durationSeconds});
    }
};
