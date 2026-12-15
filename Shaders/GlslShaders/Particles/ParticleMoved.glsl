// What ParticleContacts.glsl leaves of each particle to ParticleContactVelocities.glsl.

// Beyond these, the touched particles are looked for again.
const uint MaxListedTouches = 16;

struct MovedParticle {
    // xyz: its velocity, with what stopped it in this substep. w: its radius.
    vec4 Velocity;
    // xyz: how much the other particles moved it. w: how many of them it touched.
    vec4 Push;
    // xyz: the speeds that its contacts with other particles want along their normals.
    vec4 Wanted;
    // xyz: how much the constraints and the other particles changed its motion in this substep.
    vec4 Correction;
    // The particles it touched, in order: the first MaxListedTouches. See Docs/Physics.md.
    uint Touched[MaxListedTouches];
};
