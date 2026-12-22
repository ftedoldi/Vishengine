#include "GravityLimits.h"

#include "Shaders/GlslShaders/Particles/ParticleConstants.h"

#include <glm/geometric.hpp>

namespace VE::GravityLimits {

float FindLeavingTravel(const glm::vec3 gravity, const float substepSeconds) {
    return VE::Particle::LeavingSubsteps * glm::length(gravity) * substepSeconds * substepSeconds;
}

float FindRestingSpeed(const glm::vec3 gravity, const float substepSeconds) {
    return VE::Particle::RestingSubsteps * glm::length(gravity) * substepSeconds;
}

float FindStepSlack(const glm::vec3 gravity, const float stepSeconds) {
    return glm::length(gravity) * stepSeconds * stepSeconds;
}

}
