#version 460 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aTexCoord;
layout (location = 2) in vec3 aNormal;

#include "../Common/Camera.glsl"
#include "../Common/SceneInstances.glsl"

layout (location = 0) out vec2 TexCoord;
layout (location = 1) out vec3 FragViewPosition;
layout (location = 2) out vec3 NormalViewDirection;
layout (location = 3) out vec3 FragWorldPosition;
layout (location = 4) flat out uint MaterialIndex;

void main() {
    TexCoord = aTexCoord;

    InstanceData instanceData = instances[FindInstance()];
    MaterialIndex = drawableInfos[instanceData.DrawableID].MaterialIndex;

    const vec3 rotatedNormalWorld = Rotate(instanceData.WorldRotation, aNormal);
    NormalViewDirection = (View * vec4(rotatedNormalWorld, 0.0)).xyz;

    FragWorldPosition = ToWorld(instanceData, aPos);
    const vec4 viewPosition = View * vec4(FragWorldPosition, 1.0);
    FragViewPosition = viewPosition.xyz;

    gl_Position = Projection * viewPosition;
}
