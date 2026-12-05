#version 460 core
#extension GL_ARB_shader_draw_parameters : require

layout (location = 0) in vec3 aPos;

#include "Camera.glsl"
#include "SceneInstances.glsl"

void main() {
    gl_Position = Projection * View * vec4(ToWorld(instances[FindInstance()], aPos), 1.0);
}
