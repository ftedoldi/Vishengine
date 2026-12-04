// Whether two particles touch, and how the contact is shared between them, for the two shaders of the contacts between particles
// (ParticleContacts.glsl, ParticleContactVelocities.glsl), which include this file after ParticleCells.glsl: both must find the
// same contacts. They declare positions (xyz, and the inverse mass), and RadiusOf(particle). See GpuParticleSolver.

// Which of the two crowdings of each particle (see LinkCrowding) is the one of the substep before this.
uniform uint ReadCrowding;
// Of the particles that collide: how far from a particle the center of one that touches it can be, beyond its own radius.
uniform float LargestRadius;
// Two particles closer than this are in the same place: there is no direction to push them apart along.
uniform float SamePlaceDistance;

// Two particles of an object that is kept out of itself go through each other when they are no further than this at rest, in the
// distance they are kept at: the ones at that distance and the ones a rounding beyond it, as the particles of a cloth along its
// threads.
const float NextToEachOther = 1.001;

// A contact of a particle with another one.
struct Touch {
    // From the other particle to this one.
    vec3 Normal;
    // How much they overlap.
    float Depth;
    // The part of the contact that moves this particle: the two are moved by their inverse masses, and by less when the contacts
    // of either are crowded.
    float Share;
};

// The contacts of a particle whose normals are remembered, to find how crowded they are: the ones beyond these count as if they
// pushed along every other.
const uint MaxCrowdingTouches = 16;

// A particle with several contacts is half as crowded again: its contacts push by two thirds. Pushed all at once, the contacts
// of a row of particles (a column) would otherwise hand the same error back and forth forever, each undoing what the ones next
// to it did: with two thirds it is a third at the next substep. Measured on a column of 20 spheres: with 1 its top never stops
// (0.2 m/s after 10 s), with 1.5 it is still after 3.
const float SeveralTouchesCrowding = 1.5;

// How crowded the contacts of a particle are: how many times too far they push it out of the deepest of them, together. All the
// particles are pushed at once, each contact as if it was the only one: a particle that several push the same way would go that
// many times too far, so each of its contacts pushes by 1 / this. 1 for a contact alone, or for two on opposite sides, as the
// ones of a sphere in a column; 2 for the sphere that lies as deep on three others. A contact counts for how deep it is, of the
// deepest: the many that barely touch, as the particles next to each other in a cloth that is kept out of itself, count for
// nothing, and do not make the one that matters push less (measured on a cloth that hangs and folds on the floor: counted
// each as one, its particles stayed at 0.44 of the distance they are kept at, of 0.96 on the CPU).
// It is the averaging of Macklin et al., "Unified Particle Physics for Real-Time Applications", 2014, eq. 13 (what pushes a
// particle is divided by how many contacts it has), with two differences, each measured against it on 2026-12-04:
// - there each particle divides by its own count, so the two of a contact are moved by different shares, and the momentum is
//   not kept (said of it by M. Mueller, Ten Minute Physics 16). Measured on 300 spheres that fall into each other with nothing
//   else: their momentum changed by 12 kg m/s of 76 in a second. Here the two share the larger of their two numbers, and it is
//   kept to 1e-4;
// - a contact counts for its depth and for where it pushes, not for one. Counting each for one, shared the same way, passes
//   every test too, but a cloth that is carried under a floor then goes through itself as it comes out (3 to 36 times in
//   *ClothThroughItself*, none with this).
// The factor of that equation above 1 pushes two spheres that touch only each other further than they overlap: 1.5 broke nine
// tests.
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
        // Two of the same object: they go through each other, unless the object is kept out of itself and they are further than
        // that when it is at rest. The ones that are not are next to each other on a thread, which holds them.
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
    // In the same place they are taken apart along any direction: up, where a floor leaves room. Opposite for the two.
    touch.Normal = distanceBetween < SamePlaceDistance ? vec3(0.0, searcher.Particle > other ? 1.0 : -1.0, 0.0) : difference / distanceBetween;
    touch.Depth = minimum - distanceBetween;
    // The crowding of the substep before, which both know: the same number for the two particles of a contact, so that what one
    // gets the other gives.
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
    // A slot has the particles of several cells, and several of the cells that are looked into may have the same slot: only the
    // particles of this cell, so that each is found once.
    if (CellOf(otherPositionAndWeight.xyz) != cell) {
        return false;
    }
    return FindTouchOf(searcher, other, otherPositionAndWeight, touch);
}
