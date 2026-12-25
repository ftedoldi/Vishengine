#version 460 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aTexCoord;
layout (location = 2) in vec3 aNormal;

#include "../Common/Camera.glsl"
#include "../Common/SceneInstances.glsl"

layout (location = 0) out vec2 TexCoord;
layout (location = 1) out vec3 NormalViewDirection;
layout (location = 2) flat out uint MaterialIndex;

// The same depths as SceneVertex.glsl.
invariant gl_Position;

void main() {
    TexCoord = aTexCoord;

    InstanceData instanceData = instances[FindInstance()];
    MaterialIndex = drawableInfos[instanceData.DrawableID].MaterialIndex;

    NormalViewDirection = (View * vec4(ToWorldNormal(instanceData, aNormal), 0.0)).xyz;

    gl_Position = ToClip(ToWorld(instanceData, aPos));
}
