#include "GravityLimits.h"

#include "Shaders/GlslShaders/Particles/ParticleConstants.h"

#include <glm/geometric.hpp>

namespace VE::GravityLimits {

float FindMaxDepenetrationMotion(const glm::vec3 gravity, const float substepSeconds) {
    return VE::Particle::DepenetrationSubsteps * glm::length(gravity) * substepSeconds * substepSeconds;
}

float FindRestitutionThreshold(const glm::vec3 gravity, const float substepSeconds) {
    return VE::Particle::RestitutionThresholdSubsteps * glm::length(gravity) * substepSeconds;
}

float FindStepSlack(const glm::vec3 gravity, const float stepSeconds) {
    return glm::length(gravity) * stepSeconds * stepSeconds;
}

}
