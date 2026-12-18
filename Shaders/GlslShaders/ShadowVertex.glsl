#version 460 core

layout (location = 0) in vec3 aPos;

#include "Camera.glsl"
#include "SceneInstances.glsl"

void main() {
    gl_Position = Projection * View * vec4(ToWorld(instances[FindInstance()], aPos), 1.0);
}
