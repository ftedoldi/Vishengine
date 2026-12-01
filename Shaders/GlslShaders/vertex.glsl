#version 460 core
#extension GL_ARB_shader_draw_parameters : require

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aTexCoord;
layout (location = 2) in vec3 aNormal;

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
out vec3 FragViewPosition;
out vec3 NormalViewDirection;
out vec4 FragLightSpacePosition;

uniform mat4 Projection;
uniform mat4 View;
uniform mat4 LightSpaceMatrix;

vec3 RotateVectorByQuaternion(vec4 quaternion, vec3 vector);

void main() {
    TexCoord = aTexCoord;

    InstanceData instanceData = instances[visibleInstances[gl_InstanceID + gl_BaseInstanceARB]];

    const vec3 rotatedNormalWorld = RotateVectorByQuaternion(instanceData.WorldRotation, aNormal);
    NormalViewDirection = (View * vec4(rotatedNormalWorld, 0.0)).xyz;

    const float scale = instanceData.WorldPositionAndScale.w;
    const vec3 worldPosition = instanceData.WorldPositionAndScale.xyz;
    const vec3 scaledPosition = aPos * scale;
    const vec3 worldFragPosition = RotateVectorByQuaternion(instanceData.WorldRotation, scaledPosition) + worldPosition;

    const vec4 viewPosition = View * vec4(worldFragPosition, 1.0);
    FragViewPosition = viewPosition.xyz;

    FragLightSpacePosition = LightSpaceMatrix * vec4(worldFragPosition, 1.0);

    gl_Position = Projection * viewPosition;
}

vec3 RotateVectorByQuaternion(vec4 quaternion, vec3 vector) {
    return vector + 2.0 * cross(quaternion.xyz, cross(quaternion.xyz, vector) + quaternion.w * vector);
}