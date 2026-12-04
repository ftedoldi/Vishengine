// The contacts of a particle with what does not give way, the planes and the solids, for the shaders that end a substep
// (ParticleVelocities.glsl, ParticleContacts.glsl, ParticleContactVelocities.glsl), which include this file: the same as the ones
// of ParticleSolver, which explains the numbers. See GpuParticleSolver.

// The planes, PlaneSize elements for each, and after them the solids, SolidSize for each. All in a buffer: the shaders of the
// contacts between particles have no place for another one.
// A plane: xyz its normal and w its distance (a particle stays where dot(normal, position) + distance >= radius), then how fast
// its surface goes along its normal where a position is: dot(xyz, position) + w.
// A solid: xyz its center and w its kind (see Sphere, Box and Capsule); its rotation, a quaternion (x, y, z, w); xyz half its
// sides, or its radius in x, and for a capsule half the length of its axis in y; xyz the velocity of its center; xyz the axis it
// turns around, as long as the angle it turns by in a second.
layout (std430, binding = 5) readonly buffer Colliders { vec4 colliders[]; };

const uint PlaneSize = 2;
const uint SolidSize = 5;
// As SolidKind.
const float Sphere = 0.0;
const float Box = 1.0;
const float Capsule = 2.0;

uniform uint PlaneCount;
uniform uint SolidCount;
uniform float SubstepSeconds;
// How far leaving an overlap that was already there may take a particle, as a motion.
uniform float Allowance;
// Slower impacts do not bounce.
uniform float RestingSpeed;
uniform float Restitution;
// How hard a contact holds what slides along it, of how hard it pushes.
uniform float Friction;

// The colliders that a particle can touch in a substep and have its speed set by: the ones beyond these still push it out.
const uint MaxTouchedColliders = 8;

// The colliders that pushed a particle in this substep.
struct TouchedColliders {
    uint Count;
    // Out of each, where the particle was.
    vec3 Normals[MaxTouchedColliders];
    // How fast the particle was leaving each (negative: coming) before it pushed, and how fast its surface goes.
    float SpeedsBefore[MaxTouchedColliders];
    float SurfaceSpeeds[MaxTouchedColliders];
};

// Of what the two sides of a contact slid along each other in this substep, what the friction takes back: all of it, or as much
// as it can hold. slide: along the contact. hold: the friction times how far the contact pushes.
vec3 SlideTakenBack(const vec3 slide, const float hold) {
    const float slid = length(slide);
    return slid > hold ? slide * (hold / slid) : slide;
}

vec3 Rotate(const vec4 rotation, const vec3 vector) {
    return vector + 2.0 * cross(rotation.xyz, cross(rotation.xyz, vector) + rotation.w * vector);
}

// Where a point is with respect to the surface of a solid, as FindSurface() of Solid.cpp: the way out of it, and how far from
// the surface the point is, which is negative inside.
vec4 FindSurface(const uint solid, const vec3 point) {
    const vec3 fromCenter = point - colliders[solid].xyz;
    if (colliders[solid].w == Sphere) {
        const float distanceFromCenter = length(fromCenter);
        return vec4(distanceFromCenter > 0.0 ? fromCenter / distanceFromCenter : vec3(0.0, 1.0, 0.0), distanceFromCenter - colliders[solid + 2].x);
    }
    // In the space of the solid, where its sides are along the axes.
    const vec4 rotation = colliders[solid + 1];
    const vec3 local = Rotate(vec4(-rotation.xyz, rotation.w), fromCenter);
    if (colliders[solid].w == Capsule) {
        // From the point of its axis that is the nearest: a sphere around it.
        const float halfLength = colliders[solid + 2].y;
        const vec3 fromAxis = local - vec3(0.0, clamp(local.y, -halfLength, halfLength), 0.0);
        const float distanceFromAxis = length(fromAxis);
        return vec4(Rotate(rotation, distanceFromAxis > 0.0 ? fromAxis / distanceFromAxis : vec3(1.0, 0.0, 0.0)), distanceFromAxis - colliders[solid + 2].x);
    }
    // How far beyond each pair of faces the point is: negative between the two.
    const vec3 beyond = abs(local) - colliders[solid + 2].xyz;
    const vec3 outside = max(beyond, 0.0);
    const float distanceOutside = length(outside);
    if (distanceOutside > 0.0) {
        // Outside: away from the point of the box that is the nearest, on a face, an edge or a corner.
        return vec4(Rotate(rotation, sign(local) * outside / distanceOutside), distanceOutside);
    }
    // Inside: out of the face that is the nearest.
    const int axis = beyond.x > beyond.y ? (beyond.x > beyond.z ? 0 : 2) : (beyond.y > beyond.z ? 1 : 2);
    vec3 normal = vec3(0.0);
    normal[axis] = local[axis] < 0.0 ? -1.0 : 1.0;
    return vec4(Rotate(rotation, normal), beyond[axis]);
}

// A collider pushes a particle out of it.
// separation: how far out of it the particle is, which is less than 0. surfaceSpeed: how fast its surface goes along normal where
// the particle is. surfaceVelocity: how its surface moves along itself there. leavingTravel: how far out of an overlap that was
// already there the particle is taken in a substep, at the most.
void PushOut(const vec3 normal, const float separation, const float surfaceSpeed, const vec3 surfaceVelocity, const float leavingTravel, inout vec3 position,
             inout vec3 correction, const vec3 velocity, inout TouchedColliders touched) {
    if (touched.Count < MaxTouchedColliders) {
        touched.Normals[touched.Count] = normal;
        touched.SpeedsBefore[touched.Count] = dot(normal, velocity) - surfaceSpeed;
        touched.SurfaceSpeeds[touched.Count] = surfaceSpeed;
        ++touched.Count;
    }
    // The part of the overlap that the particle made in this substep, by its motion, is stopped. The rest was already there: it
    // only moves the particle out, and by no more than leavingTravel (as the largest speed at which an overlap is left in
    // Macklin et al., "Small Steps in Physics Simulation", 2019, eq. 10: the overlap that was there is left at that speed).
    const float stopped = clamp((Allowance + surfaceSpeed * SubstepSeconds - dot(normal, velocity * SubstepSeconds + correction)) / -separation, 0.0, 1.0);
    position += (-separation * stopped + min(-separation * (1.0 - stopped), leavingTravel)) * normal;
    correction -= stopped * separation * normal;

    // What it slid along the surface in this substep is taken back.
    const vec3 slide = velocity * SubstepSeconds + correction - surfaceVelocity * SubstepSeconds;
    const vec3 back = SlideTakenBack(slide - dot(slide, normal) * normal, Friction * -separation);
    position -= back;
    correction -= back;
}

// The planes and then the solids push a particle out of them, one after the other.
// position: where it is, and where it is put. correction: how much its motion was changed in this substep, to which what stops
// it here is added. velocity: the one of its free motion. radius: 0 for a particle that does not collide. leavingTravel: see
// PushOut().
void PushOutOfColliders(inout vec3 position, inout vec3 correction, const vec3 velocity, const float radius, const float leavingTravel,
                        out TouchedColliders touched) {
    touched.Count = 0;
    if (radius <= 0.0) {
        return;
    }
    for (uint plane = 0; plane < PlaneCount; ++plane) {
        const vec4 normalAndDistance = colliders[PlaneSize * plane];
        const float separation = dot(normalAndDistance.xyz, position) + normalAndDistance.w - radius;
        if (separation < 0.0) {
            // A plane that moves: how fast its surface comes, where the particle is. Along itself, a plane does not move.
            const vec4 speed = colliders[PlaneSize * plane + 1];
            PushOut(normalAndDistance.xyz, separation, dot(speed.xyz, position) + speed.w, vec3(0.0), leavingTravel, position, correction, velocity, touched);
        }
    }
    for (uint index = 0; index < SolidCount; ++index) {
        const uint solid = PlaneSize * PlaneCount + SolidSize * index;
        const vec4 normalAndDistance = FindSurface(solid, position);
        const float separation = normalAndDistance.w - radius;
        if (separation < 0.0) {
            // A solid that moves and turns: how its surface goes where the particle is.
            const vec3 surfaceVelocity = colliders[solid + 3].xyz + cross(colliders[solid + 4].xyz, position - colliders[solid].xyz);
            PushOut(normalAndDistance.xyz, separation, dot(normalAndDistance.xyz, surfaceVelocity), surfaceVelocity, leavingTravel, position, correction, velocity,
                    touched);
        }
    }
}

// The colliders that a particle touched set its speed along their normals.
// velocity: what the particle did in this substep, with what stopped it.
void SetSpeedsAlongColliders(inout vec3 velocity, const TouchedColliders touched) {
    for (uint index = 0; index < touched.Count; ++index) {
        const vec3 normal = touched.Normals[index];
        const float normalSpeed = dot(normal, velocity) - touched.SurfaceSpeeds[index];
        // Coming: it bounces back by the restitution. Already leaving: it goes on as it was, the push does not add to it.
        const bool isImpact = touched.SpeedsBefore[index] < -RestingSpeed;
        const float wantedSpeed = isImpact ? -Restitution * touched.SpeedsBefore[index] : max(touched.SpeedsBefore[index], 0.0);
        velocity += (wantedSpeed - normalSpeed) * normal;
    }
}
