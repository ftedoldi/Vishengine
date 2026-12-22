#version 460 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aTexCoord;

#include "../Common/Camera.glsl"
#include "../Common/SceneInstances.glsl"

layout (location = 0) out vec2 TexCoord;
layout (location = 1) flat out uint InstanceIndex;
layout (location = 2) flat out uint MaterialIndex;

void main() {
    TexCoord = aTexCoord;
    InstanceIndex = FindInstance();

    InstanceData instanceData = instances[InstanceIndex];
    MaterialIndex = drawableInfos[instanceData.DrawableID].MaterialIndex;
    gl_Position = Projection * (View * vec4(ToWorld(instanceData, aPos), 1.0));
}
