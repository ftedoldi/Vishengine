#version 460 core
#include "../Common/Bindings.h"

// The light of a view as the image that is shown: exposed, brought to what a display can show, and encoded for it (sRGB).

layout (location = 0) in vec2 TexCoords;

layout (location = 0) out vec4 FragColor;

layout (binding = ViewLightBinding) uniform sampler2D ViewLight;

// As ToneMappingConstants of ToneMappingSystem.cpp.
layout (std140, push_constant) uniform PushConstants {
    // How many times the light is taken.
    float Exposure;
    // 0 or 1.
    uint RollsOff;
};

// Below it the colors are as they were computed.
const float ShoulderStart = 0.8;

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

void main() {
    const vec3 light = max(texture(ViewLight, TexCoords).rgb * Exposure, vec3(0.0));
    FragColor = vec4(Encode(min(RollsOff != 0u ? RollOff(light) : light, vec3(1.0))), 1.0);
}
