#version 460 core
#include "Bindings.h"

out vec4 FragColor;

in vec2 TexCoords;

layout (binding = ScreenTextureBinding) uniform sampler2D screenTexture;

void main()
{
    vec3 col = texture(screenTexture, TexCoords).rgb;
    FragColor = vec4(col, 1.0);
}