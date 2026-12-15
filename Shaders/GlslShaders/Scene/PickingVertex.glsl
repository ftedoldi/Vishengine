#version 460 core
#extension GL_ARB_shader_draw_parameters : require

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aTexCoord;

#include "../Common/Camera.glsl"
#include "../Common/SceneInstances.glsl"

out vec2 TexCoord;
flat out uint InstanceIndex;
flat out uint MaterialIndex;

void main() {
    TexCoord = aTexCoord;
    InstanceIndex = FindInstance();

    InstanceData instanceData = instances[InstanceIndex];
    MaterialIndex = drawableInfos[instanceData.DrawableID].MaterialIndex;
    gl_Position = Projection * (View * vec4(ToWorld(instanceData, aPos), 1.0));
}
