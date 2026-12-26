#version 460 core
#include "SkyFog.glsl"
#include "SkyRadiance.glsl"

// The sky, where a view has nothing in front of it.

layout (location = 0) in vec2 TexCoords;

layout (location = 0) out vec4 FragColor;

// Where the camera sees a point of its view, in the world.
vec3 FindViewDirection(const vec2 clip) {
    // An orthographic camera looks the same way everywhere.
    const bool isPerspective = Projection[3][3] == 0.0;
    const vec3 direction = isPerspective ? vec3((clip.x + Projection[2][0]) / Projection[0][0], (clip.y + Projection[2][1]) / Projection[1][1], -1.0) : vec3(0.0, 0.0, -1.0);
    return normalize(transpose(mat3(View)) * direction);
}

void main() {
    // The rows of an image go down.
    const vec3 direction = FindViewDirection(vec2(2.0, -2.0) * TexCoords + vec2(-1.0, 1.0));
    FragColor = vec4(ApplyFogToSky(FindSkyRadiance(direction), direction), 1.0);
}
