// The contacts of a particle with the planes, for the shaders that end a substep (ParticleVelocities.glsl, ParticleContacts.glsl,
// ParticleContactVelocities.glsl), which include this file: the same as the contacts with the planes of ParticleSolver, which
// explains the numbers. See GpuParticleSolver.

struct MovingPlane {
    // xyz: normal. w: distance. A particle stays where dot(normal, position) + distance >= radius.
    vec4 Plane;
    // How fast its surface goes along its normal where a position is: dot(xyz, position) + w.
    vec4 Speed;
};

layout (std430, binding = 5) readonly buffer Planes { MovingPlane planes[]; };

uniform uint PlaneCount;
uniform float SubstepSeconds;
// How far leaving an overlap that was already there may take a particle, as a motion.
uniform float Allowance;
// Slower impacts do not bounce.
uniform float RestingSpeed;
uniform float Restitution;
// How hard a contact holds what slides along it, of how hard it pushes.
uniform float Friction;

// The planes that a particle can touch in a substep and have its speed set by: the ones beyond these still push it out.
const uint MaxTouchedPlanes = 8;

// The planes that pushed a particle in this substep.
struct TouchedPlanes {
    uint Count;
    uint Planes[MaxTouchedPlanes];
    // How fast the particle was leaving each (negative: coming) before it pushed, and how fast its surface goes.
    float SpeedsBefore[MaxTouchedPlanes];
    float PlaneSpeeds[MaxTouchedPlanes];
};

// Of what the two sides of a contact slid along each other in this substep, what the friction takes back: all of it, or as much
// as it can hold. slide: along the contact. hold: the friction times how far the contact pushes.
vec3 SlideTakenBack(const vec3 slide, const float hold) {
    const float slid = length(slide);
    return slid > hold ? slide * (hold / slid) : slide;
}

// The planes push a particle back above them, one after the other.
// position: where it is, and where it is put. correction: how much its motion was changed in this substep, to which what stops
// it here is added. velocity: the one of its free motion. radius: 0 for a particle that does not collide.
void PushOutOfPlanes(inout vec3 position, inout vec3 correction, const vec3 velocity, const float radius, out TouchedPlanes touched) {
    touched.Count = 0;
    if (radius <= 0.0) {
        return;
    }
    for (uint plane = 0; plane < PlaneCount; ++plane) {
        const vec3 normal = planes[plane].Plane.xyz;
        const float separation = dot(normal, position) + planes[plane].Plane.w - radius;
        if (separation < 0.0) {
            const float planeSpeed = dot(planes[plane].Speed.xyz, position) + planes[plane].Speed.w;
            if (touched.Count < MaxTouchedPlanes) {
                touched.Planes[touched.Count] = plane;
                touched.SpeedsBefore[touched.Count] = dot(normal, velocity) - planeSpeed;
                touched.PlaneSpeeds[touched.Count] = planeSpeed;
                ++touched.Count;
            }
            // The part of the overlap that the particle made in this substep, by its motion, is stopped. The rest was already
            // there: it only moves the particle out.
            const float stopped = clamp((Allowance + planeSpeed * SubstepSeconds - dot(normal, velocity * SubstepSeconds + correction)) / -separation, 0.0, 1.0);
            position -= separation * normal;
            correction -= stopped * separation * normal;

            // What it slid along the plane in this substep is taken back. Along it, a plane does not move.
            const vec3 slide = velocity * SubstepSeconds + correction;
            const vec3 back = SlideTakenBack(slide - dot(slide, normal) * normal, Friction * -separation);
            position -= back;
            correction -= back;
        }
    }
}

// The planes that a particle touched set its speed along their normals.
// velocity: what the particle did in this substep, with what stopped it.
void SetSpeedsAlongPlanes(inout vec3 velocity, const TouchedPlanes touched) {
    for (uint index = 0; index < touched.Count; ++index) {
        const vec3 normal = planes[touched.Planes[index]].Plane.xyz;
        const float normalSpeed = dot(normal, velocity) - touched.PlaneSpeeds[index];
        // Coming: it bounces back by the restitution. Already leaving: it goes on as it was, the push does not add to it.
        const bool isImpact = touched.SpeedsBefore[index] < -RestingSpeed;
        const float wantedSpeed = isImpact ? -Restitution * touched.SpeedsBefore[index] : max(touched.SpeedsBefore[index], 0.0);
        velocity += (wantedSpeed - normalSpeed) * normal;
    }
}
