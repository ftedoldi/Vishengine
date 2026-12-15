#version 460 core
#extension GL_ARB_shader_draw_parameters : require

layout (location = 0) in vec3 aPos;

#include "../Common/Camera.glsl"
#include "../Common/SceneInstances.glsl"

void main() {
    gl_Position = Projection * View * vec4(ToWorld(instances[FindInstance()], aPos), 1.0);
}
