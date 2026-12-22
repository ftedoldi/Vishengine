#pragma once

#include <glm/vec3.hpp>

#include <vector>

/**
 * \brief The lines drawn over the views that show debug lines, in world space. Whoever wants a line adds it and can
 *  forget it: it goes when its time is over.
 */
struct DebugLines {
    /**
     * \brief A line, and for how long it is still drawn.
     */
    struct Line {
        glm::vec3 Start{};
        glm::vec3 End{};
        glm::vec3 Color{};
        float RemainingSeconds{};
    };

    std::vector<Line> Lines{};

    /**
     * \brief Adds a line. It is drawn at least once, also when it lasts no time.
     * \param start Where the line starts, in the world.
     * \param end Where the line ends, in the world.
     * \param color The color of the line, from 0 to 1.
     * \param durationSeconds For how long the line is drawn, in seconds.
     */
    void Add(glm::vec3 start, glm::vec3 end, glm::vec3 color, float durationSeconds = 0.f);
};
