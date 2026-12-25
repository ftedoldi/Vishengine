#version 460 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aTexCoord;

#include "../Common/Camera.glsl"
#include "../Common/SceneInstances.glsl"

layout (location = 0) out vec2 TexCoord;

void main() {
    TexCoord = aTexCoord;
    gl_Position = Projection * View * vec4(ToWorld(instances[FindInstance()], aPos), 1.0);
}
