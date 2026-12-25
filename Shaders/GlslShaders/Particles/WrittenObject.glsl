// An object made of particles whose vertices are written: as WrittenObject of ParticleVertexWriter.h (std430).

struct WrittenObject {
    // From the space of the particles to the one of the entity, both in meters.
    mat4 ParticleToEntity;
    uint FirstParticle;
    uint ParticleCount;
    // Of a cloth: how many particles a row has.
    uint Columns;
    // Its first vertex in the buffers of the meshes.
    uint BaseVertex;
    // The scale of the entity, which its mesh is drawn with.
    vec3 Scale;
    // Of a rope, in meters.
    float Radius;
    // Its mesh in the boxes of the meshes.
    uint MeshIndex;
};
