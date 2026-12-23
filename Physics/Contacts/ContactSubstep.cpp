#include "ContactSubstep.h"

#include <glm/geometric.hpp>

#include <algorithm>

glm::vec3 ContactSubstep::MotionOf(const uint32_t particle) const {
    return Particles.Velocities[particle] * Seconds + Particles.Corrections[particle];
}

void ContactSubstep::Move(const uint32_t particle, const glm::vec3 offset, const float motionShare) const {
    // A fixed particle is not written, not even with the same value: another thread may read it.
    if (Particles.InverseMasses[particle] > 0.f) {
        Particles.Positions[particle] += offset;
        Particles.Corrections[particle] += motionShare * offset;
    }
}

glm::vec3 ContactSubstep::FindSlideTakenBack(const glm::vec3 slide, const float depth) const {
    // Coulomb friction in positions (Macklin 2014), as SlideTakenBack of ParticleColliders.glsl.
    const auto hold{Friction * depth};
    const auto length{glm::length(slide)};
    return length > hold ? slide * (hold / length) : slide;
}

float ContactBounce::FindSpeedAfter(const float speedBefore) const {
    // Coming closer: bounce by the restitution. Going apart: unchanged.
    return speedBefore < -RestingSpeed ? -Restitution * speedBefore : std::max(speedBefore, 0.f);
}
