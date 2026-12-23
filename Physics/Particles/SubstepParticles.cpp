#include "SubstepParticles.h"

void SubstepParticles::Move(const uint32_t particle, const glm::vec3 offset, const float motionShare) const {
    // A fixed particle is not written, not even with the same value: another thread may read it.
    if (InverseMasses[particle] > 0.f) {
        Positions[particle] += offset;
        Corrections[particle] += motionShare * offset;
    }
}
