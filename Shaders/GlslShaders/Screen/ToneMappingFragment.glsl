#version 460 core
#include "../Common/Bindings.h"
#include "../Common/SceneConstants.h"

// The light of a view as the image that is shown: exposed, brought to what a display can show, and encoded for it (sRGB).

layout (location = 0) out vec4 FragColor;

layout (binding = SceneColorBinding) uniform sampler2DMS SceneColor;

// As ToneMappingConstants of ToneMappingSystem.cpp.
layout (std140, push_constant) uniform PushConstants {
    // How many times the light is taken.
    float Exposure;
    // 0 or 1.
    uint RollsOff;
};

// Below it the colors are as they were computed.
const float ShoulderStart = 0.8;

// How large the noise is, in steps of the image. Less than one: a color that is a step stays, though the 16 bits of the light have rounded it.
const float NoiseSize = 0.85;

// How fast what is too bright loses its color.
const float Desaturation = 0.15;

// The shoulder of Khronos PBR Neutral (Khronos Group, 2024, CC BY 4.0): the hue stays. Without its offset in the dark colors, which is for
// the reflections of physically based materials.
vec3 RollOff(const vec3 color) {
    const float peak = max(color.r, max(color.g, color.b));
    if (peak < ShoulderStart) {
        return color;
    }
    const float room = 1.0 - ShoulderStart;
    const float shownPeak = 1.0 - room * room / (peak + room - ShoulderStart);
    const float whiteness = 1.0 - 1.0 / (Desaturation * (peak - shownPeak) + 1.0);
    return mix(color * shownPeak / peak, vec3(shownPeak), whiteness);
}

// IEC 61966-2-1. The color is from 0 to 1.
vec3 Encode(const vec3 color) {
    return mix(1.055 * pow(color, vec3(1.0 / 2.4)) - 0.055, 12.92 * color, lessThanEqual(color, vec3(0.0031308)));
}

// What a display can show of an amount of light.
vec3 Show(const vec3 light) {
    const vec3 exposed = max(light * Exposure, vec3(0.0));
    return min(RollsOff != 0u ? RollOff(exposed) : exposed, vec3(1.0));
}

// A number for each pixel, from 0 to 1, whose mean over the ones around it is nearly the same everywhere: the interleaved gradient noise of
// J. Jimenez, "Next Generation Post Processing in Call of Duty: Advanced Warfare", 2014.
float FindNoise(const vec2 pixel) {
    return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715))));
}

// The color between two of the steps of 8 bits that the image has becomes some pixels of one and some of the other: a slow gradient has no
// bands. RTR, 4th edition, 23.6.
vec3 Dither(const vec3 encoded) {
    return encoded + NoiseSize * (FindNoise(gl_FragCoord.xy) - 0.5) / 255.0;
}

void main() {
    // The mean of the samples of the pixel, of what is shown and not of the light: next to a very bright one the others would not count, and
    // the edge would have a step again.
    vec3 shown = vec3(0.0);
    for (int i = 0; i < int(SampleCount); ++i) {
        shown += Show(texelFetch(SceneColor, ivec2(gl_FragCoord.xy), i).rgb);
    }
    FragColor = vec4(Dither(Encode(shown / float(SampleCount))), 1.0);
}
