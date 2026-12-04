#include "DebugLines.h"

void DebugLines::Add(const glm::vec3 start, const glm::vec3 end, const glm::vec3 color, const float durationSeconds) {
    Lines.push_back({start, end, color, durationSeconds});
}
