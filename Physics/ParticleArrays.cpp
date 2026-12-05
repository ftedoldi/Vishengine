#include "ParticleArrays.h"

void ParticleArrays::Resize(const std::size_t capacity) {
    Positions.resize(capacity, glm::vec3{0.f});
    Velocities.resize(capacity, glm::vec3{0.f});
    Corrections.resize(capacity, glm::vec3{0.f});
    InverseMasses.resize(capacity, 0.f);
    Radii.resize(capacity, 0.f);
    Groups.resize(capacity, 0);
    RestPositions.resize(capacity, glm::vec3{0.f});
    SelfDistances.resize(capacity, 0.f);
}
