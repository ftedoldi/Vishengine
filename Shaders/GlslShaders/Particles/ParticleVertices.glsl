// For the shaders that move the vertices of the meshes that draw the objects made of particles: what they read, and how they write a
// vertex and find the box that holds the vertices of each object. See ParticleVertexWriter.

#include "../Common/Bindings.h"
#include "../Common/ComputeGroups.h"

// As WrittenObject of ParticleVertexWriter.h.
struct WrittenObject {
    // From the space of the particles to the one of the entity, both in meters.
    mat4 ParticleToVertex;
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
};

// xyz: where each particle is after the last step of the physics, and where it was before it.
layout (std430, binding = VertexWriterPositionBinding) readonly buffer Positions { vec4 positions[]; };
layout (std430, binding = VertexWriterPreviousPositionBinding) readonly buffer PreviousPositions { vec4 previousPositions[]; };
layout (std430, binding = VertexWriterObjectBinding) readonly buffer Objects { WrittenObject objects[]; };
// Three floats for each vertex of all the meshes: a vec3 would take four.
layout (std430, binding = VertexWriterVertexBinding) writeonly buffer Vertices { float vertices[]; };
layout (std430, binding = VertexWriterNormalBinding) writeonly buffer Normals { float normals[]; };
// Six numbers for each object: the smallest x, y, z of its vertices and the largest ones, as the unsigned integers that Sortable()
// makes of them, so that many invocations can look for them at once with atomicMin and atomicMax.
layout (std430, binding = VertexWriterBoundsBinding) buffer Bounds { uint bounds[]; };

// As WriteConstants of ParticleVertexWriter.cpp; the block is the push constants of the pipeline.
layout (std140, push_constant) uniform PushConstants {
    // How far from where the particles were to where they are they are drawn.
    float Alpha;
    // The object of the invocations with y = 0.
    uint FirstObject;
};

// An unsigned integer that is larger when the float is: the bits of a positive float already are, after the ones of the negative
// floats, which are the other way around.
uint Sortable(const float value) {
    const uint bits = floatBitsToUint(value);
    return (bits & 0x80000000u) != 0u ? ~bits : bits | 0x80000000u;
}

// Where a particle of an object is drawn, in the space of the entity, in meters.
vec3 FindDrawn(const uint object, const uint index) {
    const uint particle = objects[object].FirstParticle + index;
    const vec3 position = mix(previousPositions[particle].xyz, positions[particle].xyz, Alpha);
    return (objects[object].ParticleToVertex * vec4(position, 1.0)).xyz;
}

// The position and the normal are in meters: what the scale of the entity does to them is undone.
void WriteVertex(const uint object, const uint vertex, const vec3 positionInMeters, const vec3 normalInMeters) {
    const vec3 scale = objects[object].Scale;
    // As Math::DivideOrZero(): the entity can be flat.
    const bvec3 isFlat = equal(scale, vec3(0.0));
    const vec3 position = mix(positionInMeters / mix(scale, vec3(1.0), isFlat), vec3(0.0), isFlat);
    // What is flat faces the axis without size, on the side where the surface does: as UndoScale() of ParticleMeshSystem.cpp.
    const vec3 alongAxis = normalInMeters * vec3(isFlat);
    const vec3 flatNormal = length(alongAxis) > 0.0 ? alongAxis : vec3(isFlat);
    const vec3 normal = normalize(any(isFlat) ? flatNormal : normalInMeters * scale);
    const uint written = 3u * (objects[object].BaseVertex + vertex);
    for (uint axis = 0u; axis < 3u; ++axis) {
        vertices[written + axis] = position[axis];
        normals[written + axis] = normal[axis];
        atomicMin(bounds[6u * object + axis], Sortable(position[axis]));
        atomicMax(bounds[6u * object + 3u + axis], Sortable(position[axis]));
    }
}
