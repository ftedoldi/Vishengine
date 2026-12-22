#include "CollidingObjects.h"

#include <algorithm>

namespace {

float LargestOf(const std::span<const float> values) {
    return values.empty() ? 0.f : std::ranges::max(values);
}

}

void CollidingObjects::Add(const ParticleCollision collision, const uint32_t particleCount) {
    if (collision.Radius > 0.f) {
        _looseParticleCount += collision.WithEachOther ? particleCount : 0;
        _groupedObjectCount += collision.WithEachOther ? 0 : 1;
        _largest.Radius = std::max(_largest.Radius, collision.Radius);
    }
    if (collision.SelfDistance > 0.f) {
        ++_selfObjectCount;
        _largest.SelfDistance = std::max(_largest.SelfDistance, collision.SelfDistance);
    }
}

void CollidingObjects::Remove(const ParticleCollision collision, const uint32_t particleCount) {
    // The sizes are compared as they were given, never computed.
    if (collision.Radius > 0.f) {
        _looseParticleCount -= collision.WithEachOther ? particleCount : 0;
        _groupedObjectCount -= collision.WithEachOther ? 0 : 1;
        _isLargestStale = _isLargestStale || collision.Radius == _largest.Radius;
    }
    if (collision.SelfDistance > 0.f) {
        --_selfObjectCount;
        _isLargestStale = _isLargestStale || collision.SelfDistance == _largest.SelfDistance;
    }
}

bool CollidingObjects::CanParticlesTouch() const {
    return _looseParticleCount + _groupedObjectCount >= 2 || _selfObjectCount > 0;
}

bool CollidingObjects::HasGroupedParticles() const {
    return _groupedObjectCount > 0;
}

CollisionSizes CollidingObjects::FindLargestSizes(const std::span<const float> radii, const std::span<const float> selfDistances) {
    if (_isLargestStale) {
        _largest = {.Radius = LargestOf(radii), .SelfDistance = LargestOf(selfDistances)};
        _isLargestStale = false;
    }
    return _largest;
}
