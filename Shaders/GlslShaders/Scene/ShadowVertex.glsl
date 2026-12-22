#version 460 core

layout (location = 0) in vec3 aPos;

#include "../Common/Camera.glsl"
#include "../Common/SceneInstances.glsl"

void main() {
    gl_Position = Projection * View * vec4(ToWorld(instances[FindInstance()], aPos), 1.0);
}
