// What ParticleContacts.glsl leaves of each particle to ParticleContactVelocities.glsl, which runs after it in a substep: both
// include this file. See GpuParticleSolver.

// The particles that a particle touched are listed up to these many: who touched more looks for them again.
const uint MaxListedTouches = 16;

struct MovedParticle {
    // xyz: its velocity, with what stopped it in this substep. w: its radius.
    vec4 Velocity;
    // xyz: how much the other particles moved it. w: how many of them it touched.
    vec4 Push;
    // xyz: the speeds that its contacts with the other particles want along their normals, shared as the contacts are.
    vec4 Wanted;
    // xyz: how much its motion was changed in this substep, by the constraints and by the other particles: before the colliders.
    vec4 Correction;
    // The particles it touched, in the order it found them: the first MaxListedTouches. So that the second shader does not look
    // into the cells around each particle again, as Flex and Mueller keep the neighbors of each particle (Macklin et al.,
    // "Unified Particle Physics for Real-Time Applications", 2014; Ten Minute Physics 15), here from one shader to the next.
    uint Touched[MaxListedTouches];
};
