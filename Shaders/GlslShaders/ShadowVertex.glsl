#version 460 core
#extension GL_ARB_shader_draw_parameters : require

layout (location = 0) in vec3 aPos;

struct InstanceData {
    vec4 WorldPositionAndScale;
    vec4 WorldRotation;
};

layout(std430, binding = 0) readonly buffer InstanceBuffer {
    InstanceData instances[];
};

uniform mat4 View;
uniform mat4 Projection;

vec3 RotateVectorByQuaternion(vec4 quaternion, vec3 vector) {
    return vector + 2.0 * cross(quaternion.xyz, cross(quaternion.xyz, vector) + quaternion.w * vector);
}

void main() {
    InstanceData instanceData = instances[gl_InstanceID + gl_BaseInstanceARB];

    const float scale = instanceData.WorldPositionAndScale.w;
    const vec3 worldPosition = instanceData.WorldPositionAndScale.xyz;
    const vec3 scaledPosition = aPos * scale;
    const vec3 finalWorld = RotateVectorByQuaternion(instanceData.WorldRotation, scaledPosition) + worldPosition;

    gl_Position = Projection * View * vec4(finalWorld, 1.0);
}