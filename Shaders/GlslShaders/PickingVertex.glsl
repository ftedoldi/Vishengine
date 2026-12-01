#version 460 core
#extension GL_ARB_shader_draw_parameters : require

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aTexCoord;

struct InstanceData {
    vec4 WorldPositionAndScale;
    vec4 WorldRotation;
    uint DrawableID;
    uint Padding0;
    uint Padding1;
    uint Padding2;
};

layout(std430, binding = 0) readonly buffer InstanceBuffer {
    InstanceData instances[];
};

// Filled by CullInstances.glsl.
layout(std430, binding = 1) readonly buffer VisibleInstanceBuffer {
    uint visibleInstances[];
};

out vec2 TexCoord;
flat out uint InstanceIndex;

uniform mat4 Projection;
uniform mat4 View;

vec3 RotateVectorByQuaternion(vec4 quaternion, vec3 vector) {
    return vector + 2.0 * cross(quaternion.xyz, cross(quaternion.xyz, vector) + quaternion.w * vector);
}

void main() {
    TexCoord = aTexCoord;
    InstanceIndex = visibleInstances[gl_InstanceID + gl_BaseInstanceARB];

    InstanceData instanceData = instances[InstanceIndex];
    const vec3 scaledPosition = aPos * instanceData.WorldPositionAndScale.w;
    const vec3 worldPosition = RotateVectorByQuaternion(instanceData.WorldRotation, scaledPosition) + instanceData.WorldPositionAndScale.xyz;
    gl_Position = Projection * (View * vec4(worldPosition, 1.0));
}
