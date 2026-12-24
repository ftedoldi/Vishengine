#version 460 core
#include "../Common/Bindings.h"

// Puts the blended surfaces over the light of the rest: their mean color, as much as they hide together. See SceneBlendedFragment.glsl.

layout (location = 0) in vec2 TexCoords;

layout (location = 0) out vec4 FragColor;

layout (binding = BlendedLightBinding) uniform sampler2D BlendedLight;
layout (binding = BlendedWeightBinding) uniform sampler2D BlendedWeight;

// The largest number of a float of 16 bits. What was more became infinite.
const float LargestHalf = 65504.0;

void main() {
    const vec4 light = texture(BlendedLight, TexCoords);
    // How much of what is behind is seen.
    if (light.a == 1.0) {
        discard;
    }
    const float weight = clamp(texture(BlendedWeight, TexCoords).r, 1e-6, LargestHalf);
    FragColor = vec4(min(light.rgb, vec3(LargestHalf)) / weight, 1.0 - light.a);
}
