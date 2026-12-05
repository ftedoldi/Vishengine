// Whether two particles touch, and how a contact is shared, for ParticleContacts.glsl and ParticleContactVelocities.glsl, which
// include it after ParticleCells.glsl and declare positions (xyz, inverse mass) and RadiusOf(particle).

// Which of the two crowdings of each particle (LinkCrowding) is of the substep before.
uniform uint ReadCrowding;
// How far from a particle the center of one that touches it can be, beyond its own radius.
uniform float LargestRadius;
// Two particles closer than this are in the same place: there is no direction to push them apart along.
uniform float SamePlaceDistance;

// At rest, in units of SelfDistance: no further than this, two particles of a self object are next to each other.
const float NextToEachOther = 1.001;

// A contact of a particle with another one.
struct Touch {
    // From the other particle to this one.
    vec3 Normal;
    // How much they overlap.
    float Depth;
    // The share that moves this particle: by inverse masses, and less when the contacts are crowded.
    float Share;
};

// Beyond these, a contact counts as if it pushed along every other.
const uint MaxCrowdingTouches = 16;

// With several contacts, half as crowded again, so that a column settles. See Docs/Physics.md.
const float SeveralTouchesCrowding = 1.5;

// How many times too far the contacts push a particle together: each pushes by 1 / this. Macklin 2014 eq. 13, shared by
// the two particles and weighed by depth. See Docs/Physics.md.
// normals, depths: of its first contacts. touchedCount: how many it has.
float FindCrowding(const vec3 normals[MaxCrowdingTouches], const float depths[MaxCrowdingTouches], const uint touchedCount) {
    const uint kept = min(touchedCount, MaxCrowdingTouches);
    if (kept == 0) {
        return 0.0;
    }
    uint deepest = 0;
    for (uint contact = 1; contact < kept; ++contact) {
        deepest = depths[contact] > depths[deepest] ? contact : deepest;
    }
    float crowding = 0.0;
    for (uint contact = 0; contact < kept; ++contact) {
        crowding += depths[contact] / depths[deepest] * max(dot(normals[contact], normals[deepest]), 0.0);
    }
    // The ones beyond the first, as if each was as deep and pushed the same way.
    return (touchedCount > 1 ? SeveralTouchesCrowding : 1.0) * (crowding + float(touchedCount - kept));
}

// A particle that looks for the ones it touches.
struct Searcher {
    uint Particle;
    // xyz: where it is. w: its inverse mass, which is not 0.
    vec4 PositionAndWeight;
    float Radius;
    // 0: none.
    uint Group;
    // Of its contacts in the substep before.
    float Crowding;
    // See LinkSelfDistance.
    float SelfDistance;
    // See LinkRest.
    vec3 Rest;
    // How far from it the center of a particle that it touches can be.
    float Reach;
};

vec3 RestOf(const uint particle) {
    const uint first = LinksPerParticle * particle + LinkRest;
    return vec3(uintBitsToFloat(links[first]), uintBitsToFloat(links[first + 1]), uintBitsToFloat(links[first + 2]));
}

Searcher MakeSearcher(const uint particle, const vec4 positionAndWeight, const float radius) {
    const uint first = LinksPerParticle * particle;
    Searcher searcher;
    searcher.Particle = particle;
    searcher.PositionAndWeight = positionAndWeight;
    searcher.Radius = radius;
    searcher.Group = links[first + LinkGroup] & GroupMask;
    searcher.Crowding = uintBitsToFloat(links[first + LinkCrowding + ReadCrowding]);
    searcher.SelfDistance = uintBitsToFloat(links[first + LinkSelfDistance]);
    searcher.Rest = RestOf(particle);
    searcher.Reach = max(radius + LargestRadius, searcher.SelfDistance);
    return searcher;
}

// Whether a particle touches another one.
bool FindTouchOf(const Searcher searcher, const uint other, const vec4 otherPositionAndWeight, out Touch touch) {
    float minimum;
    if (searcher.Group != 0 && (links[LinksPerParticle * other + LinkGroup] & GroupMask) == searcher.Group) {
        // Two of the same object: only if it is kept out of itself, and they are not next to each other at rest.
        minimum = distance(searcher.Rest, RestOf(other)) > searcher.SelfDistance * NextToEachOther ? searcher.SelfDistance : 0.0;
    } else {
        const float otherRadius = RadiusOf(other);
        // What is in the grid only to be kept out of its own object does not touch the others.
        minimum = searcher.Radius > 0.0 && otherRadius > 0.0 ? searcher.Radius + otherRadius : 0.0;
    }
    const vec3 difference = searcher.PositionAndWeight.xyz - otherPositionAndWeight.xyz;
    const float distanceBetween = length(difference);
    if (distanceBetween >= minimum) {
        return false;
    }
    // In the same place: apart along any direction, up. Opposite for the two.
    touch.Normal = distanceBetween < SamePlaceDistance ? vec3(0.0, searcher.Particle > other ? 1.0 : -1.0, 0.0) : difference / distanceBetween;
    touch.Depth = minimum - distanceBetween;
    // The crowding of the substep before, the same for the two: what one gets the other gives.
    const float mostCrowded = max(max(searcher.Crowding, uintBitsToFloat(links[LinksPerParticle * other + LinkCrowding + ReadCrowding])), 1.0);
    touch.Share = searcher.PositionAndWeight.w / (searcher.PositionAndWeight.w + otherPositionAndWeight.w) / mostCrowded;
    return true;
}

// Whether a particle touches another one, found in the list of the slot of cell.
bool FindTouch(const Searcher searcher, const uint other, const ivec3 cell, out Touch touch) {
    if (other == searcher.Particle) {
        return false;
    }
    const vec4 otherPositionAndWeight = positions[other];
    // Several cells share a slot: only the particles of this cell, so that each is found once.
    if (CellOf(otherPositionAndWeight.xyz) != cell) {
        return false;
    }
    return FindTouchOf(searcher, other, otherPositionAndWeight, touch);
}
