#include "SearchedParticles.h"

namespace {

// Less than this in a step, in radii of the largest particle: still.
constexpr float StillTravelInRadii{0.25f};

}

uint32_t SearchedParticles::GetCount() const {
    return static_cast<uint32_t>(Places.size());
}

MovingParticle SearchedParticles::Get(const uint32_t index) const {
    const auto place{Places[index]};
    return {.Position = Positions[place], .Motion = Motions[index], .Radius = Radii[place], .InverseMass = InverseMasses[place], .Group = Groups[place]};
}

bool SearchedParticles::IsGrouped(const uint32_t index) const {
    return Groups[Places[index]] != 0;
}

float SearchedParticles::GetStillTravel() const {
    return StillTravelInRadii * MaxRadius;
}
