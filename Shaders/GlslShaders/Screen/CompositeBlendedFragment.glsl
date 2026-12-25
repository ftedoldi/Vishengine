#version 460 core
#include "../Common/Bindings.h"

// Puts the blended surfaces over the light of the rest: their mean color, as much as they hide together. See SceneBlendedFragment.glsl.

layout (location = 0) out vec4 FragColor;

layout (binding = AccumulatedColorBinding) uniform sampler2DMS AccumulatedColor;
layout (binding = AccumulatedWeightBinding) uniform sampler2DMS AccumulatedWeight;

// The largest number of a float of 16 bits. What was more became infinite.
const float LargestHalf = 65504.0;

void main() {
    // Once for each sample of the pixel: at the edges each has its own.
    const ivec2 pixel = ivec2(gl_FragCoord.xy);
    const vec4 light = texelFetch(AccumulatedColor, pixel, gl_SampleID);
    // How much of what is behind is seen.
    if (light.a == 1.0) {
        discard;
    }
    const float weight = clamp(texelFetch(AccumulatedWeight, pixel, gl_SampleID).r, 1e-6, LargestHalf);
    FragColor = vec4(min(light.rgb, vec3(LargestHalf)) / weight, 1.0 - light.a);
}
