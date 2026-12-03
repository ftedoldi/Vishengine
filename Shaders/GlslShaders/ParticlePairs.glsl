// Whether two particles touch, and how the contact is shared between them, for the two shaders of the contacts between particles
// (ParticleContacts.glsl, ParticleContactVelocities.glsl), which include this file after ParticleCells.glsl: both must find the
// same contacts. They declare positions (xyz, and the inverse mass), and RadiusOf(particle). See GpuParticleSolver.

// Which of the two crowdings of each particle (see LinkCrowding) is the one of the substep before this.
uniform uint ReadCrowding;
// Two particles closer than this are in the same place: there is no direction to push them apart along.
uniform float SamePlaceDistance;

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

// How crowded the contacts of a particle are: the most that the contacts push it along the normal of one of them, when each
// pushes by 1. All the particles are pushed at once, each contact as if it was the only one: a particle that several push the
// same way would go that many times too far, so each of its contacts pushes by 1 / this. 1 for a contact alone, or for two on
// opposite sides, as the ones of a sphere in a column; 2 for the sphere that lies on three others; up to the number of contacts.
// normals: of its first contacts. touchedCount: how many it has.
float FindCrowding(const vec3 normals[MaxCrowdingTouches], const uint touchedCount) {
    const uint kept = min(touchedCount, MaxCrowdingTouches);
    float crowding = 0.0;
    for (uint contact = 0; contact < kept; ++contact) {
        float along = 0.0;
        for (uint other = 0; other < kept; ++other) {
            along += max(dot(normals[contact], normals[other]), 0.0);
        }
        crowding = max(crowding, along);
    }
    return (touchedCount > 1 ? SeveralTouchesCrowding : 1.0) * (crowding + float(touchedCount - kept));
}

// Whether a particle touches another one, found in the list of the slot of cell.
// positionAndWeight, radius, group, crowding: of the particle, which is not fixed. crowding: of its contacts in the substep before.
bool FindTouch(const uint particle, const vec4 positionAndWeight, const float radius, const uint group, const float crowding, const uint other,
               const ivec3 cell, out Touch touch) {
    if (other == particle) {
        return false;
    }
    const vec4 otherPositionAndWeight = positions[other];
    // A slot has the particles of several cells, and several of the cells that are looked into may have the same slot: only the
    // particles of this cell, so that each is found once.
    if (CellOf(otherPositionAndWeight.xyz) != cell) {
        return false;
    }
    if (group != 0 && (links[4 * other + LinkGroup] & GroupMask) == group) {
        return false;
    }
    const vec3 difference = positionAndWeight.xyz - otherPositionAndWeight.xyz;
    const float distanceBetween = length(difference);
    const float minimum = radius + RadiusOf(other);
    if (distanceBetween >= minimum) {
        return false;
    }
    // In the same place they are taken apart along any direction: up, where a floor leaves room. Opposite for the two.
    touch.Normal = distanceBetween < SamePlaceDistance ? vec3(0.0, particle > other ? 1.0 : -1.0, 0.0) : difference / distanceBetween;
    touch.Depth = minimum - distanceBetween;
    // The crowding of the substep before, which both know: the same number for the two particles of a contact, so that what one
    // gets the other gives.
    const float mostCrowded = max(max(crowding, uintBitsToFloat(links[4 * other + LinkCrowding + ReadCrowding])), 1.0);
    touch.Share = positionAndWeight.w / (positionAndWeight.w + otherPositionAndWeight.w) / mostCrowded;
    return true;
}
