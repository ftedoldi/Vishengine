#version 460 core
#extension GL_ARB_shader_draw_parameters : require

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aTexCoord;
layout (location = 2) in vec3 aNormal;

#include "../Common/Camera.glsl"
#include "../Common/Lights.glsl"
#include "../Common/SceneInstances.glsl"

out vec2 TexCoord;
out vec3 FragViewPosition;
out vec3 NormalViewDirection;
out vec4 FragLightSpacePosition;
flat out uint MaterialIndex;

void main() {
    TexCoord = aTexCoord;

    InstanceData instanceData = instances[FindInstance()];
    MaterialIndex = drawableInfos[instanceData.DrawableID].MaterialIndex;

    const vec3 rotatedNormalWorld = RotateVectorByQuaternion(instanceData.WorldRotation, aNormal);
    NormalViewDirection = (View * vec4(rotatedNormalWorld, 0.0)).xyz;

    const vec3 worldFragPosition = ToWorld(instanceData, aPos);
    const vec4 viewPosition = View * vec4(worldFragPosition, 1.0);
    FragViewPosition = viewPosition.xyz;

    FragLightSpacePosition = LightSpaceMatrix * vec4(worldFragPosition, 1.0);

    gl_Position = Projection * viewPosition;
}
