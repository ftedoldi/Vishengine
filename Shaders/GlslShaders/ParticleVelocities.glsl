#version 460 core

// The last part of a substep, for each particle: the planes push it back above them, its velocity becomes what it really did (the
// free motion, plus what the constraints and the contacts added to it), and the planes it touched set its speed along their normals.
// The same as the contacts with the planes of ParticleSolver, which explains the numbers. See GpuParticleSolver.

layout (local_size_x = 64) in;

struct MovingPlane {
    // xyz: normal. w: distance. A particle stays where dot(normal, position) + distance >= radius.
    vec4 Plane;
    // How fast its surface goes along its normal where a position is: dot(xyz, position) + w.
    vec4 Speed;
};

// xyz: position. w: inverse mass, 0 for a fixed particle.
layout (std430, binding = 0) buffer Positions { vec4 positions[]; };
// xyz: velocity. w: radius, 0 for a particle that does not collide.
layout (std430, binding = 1) buffer Velocities { vec4 velocities[]; };
// xyz: how much the constraints moved the particle in this substep.
layout (std430, binding = 2) readonly buffer Corrections { vec4 corrections[]; };
layout (std430, binding = 5) readonly buffer Planes { MovingPlane planes[]; };

uniform uint ParticleCount;
uniform uint PlaneCount;
uniform float SubstepSeconds;
// How far leaving an overlap that was already there may take a particle, as a motion.
uniform float Allowance;
// Slower impacts do not bounce.
uniform float RestingSpeed;
uniform float Restitution;

// The planes that a particle can touch in a substep and have its speed set by: the ones beyond these still push it out.
const uint MaxTouchedPlanes = 8;

void main() {
    const uint particle = gl_GlobalInvocationID.x;
    if (particle >= ParticleCount) {
        return;
    }
    const vec4 positionAndWeight = positions[particle];
    // A fixed particle: nothing moves it.
    if (positionAndWeight.w == 0.0) {
        return;
    }
    const vec4 velocityAndRadius = velocities[particle];
    vec3 position = positionAndWeight.xyz;
    vec3 velocity = velocityAndRadius.xyz;
    const float radius = velocityAndRadius.w;
    vec3 correction = corrections[particle].xyz;

    uint touchedCount = 0;
    uint touchedPlanes[MaxTouchedPlanes];
    // How fast the particle was leaving each (negative: coming) before it pushed, and how fast its surface goes.
    float speedsBefore[MaxTouchedPlanes];
    float planeSpeeds[MaxTouchedPlanes];
    if (radius > 0.0) {
        for (uint plane = 0; plane < PlaneCount; ++plane) {
            const vec3 normal = planes[plane].Plane.xyz;
            const float separation = dot(normal, position) + planes[plane].Plane.w - radius;
            if (separation < 0.0) {
                const float planeSpeed = dot(planes[plane].Speed.xyz, position) + planes[plane].Speed.w;
                if (touchedCount < MaxTouchedPlanes) {
                    touchedPlanes[touchedCount] = plane;
                    speedsBefore[touchedCount] = dot(normal, velocity) - planeSpeed;
                    planeSpeeds[touchedCount] = planeSpeed;
                    ++touchedCount;
                }
                // The part of the overlap that the particle made in this substep, by its motion, is stopped. The rest was already
                // there: it only moves the particle out.
                const float stopped = clamp((Allowance + planeSpeed * SubstepSeconds - dot(normal, velocity * SubstepSeconds + correction)) / -separation, 0.0, 1.0);
                position -= separation * normal;
                correction -= stopped * separation * normal;
            }
        }
    }

    velocity += correction / SubstepSeconds;

    for (uint touched = 0; touched < touchedCount; ++touched) {
        const vec3 normal = planes[touchedPlanes[touched]].Plane.xyz;
        const float normalSpeed = dot(normal, velocity) - planeSpeeds[touched];
        // Coming: it bounces back by the restitution. Already leaving: it goes on as it was, the push does not add to it.
        const bool isImpact = speedsBefore[touched] < -RestingSpeed;
        const float wantedSpeed = isImpact ? -Restitution * speedsBefore[touched] : max(speedsBefore[touched], 0.0);
        velocity += (wantedSpeed - normalSpeed) * normal;
    }

    positions[particle].xyz = position;
    velocities[particle].xyz = velocity;
}
