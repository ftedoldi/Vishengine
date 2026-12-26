#version 460 core
#include "../Common/ComputeGroups.h"
#include "Sunlight.glsl"

// Writes the light that a height gets from all around after it was scattered more than once: the second time is found, and all the others are
// a geometric series of it. Hillaire 2020, section 5.5.

layout (local_size_x = ImageGroupSize, local_size_y = ImageGroupSize) in;

layout (binding = SkyTableLevelBinding, rgba16f) uniform writeonly image2D MultipleScattering;

const int DirectionCount = 64;
const int StepCount = 20;

// Spread evenly on the sphere.
vec3 FindDirection(const int index) {
    const float cosine = 1.0 - (2.0 * float(index) + 1.0) / float(DirectionCount);
    const float around = Pi * (1.0 + sqrt(5.0)) * float(index);
    return vec3(vec2(cos(around), sin(around)) * sqrt(1.0 - cosine * cosine), cosine).xzy;
}

// Adds what comes along a ray: the light that was scattered once, and how much would come if all the air shone with a light of 1.
void AddRay(inout vec3 light, inout vec3 transfer, const float radius, const vec3 direction, const vec3 toSun) {
    const float rayLength = FindRayLength(radius, direction.y);
    const float stepLength = rayLength / float(StepCount);
    vec3 left = vec3(1.0);
    for (int i = 0; i < StepCount; ++i) {
        const vec3 place = vec3(0.0, radius, 0.0) + (float(i) + 0.5) * stepLength * direction;
        const float placeRadius = length(place);
        const Medium medium = FindMedium(placeRadius);
        const vec3 scattering = medium.Rayleigh + medium.Mie;
        const vec3 stepLeft = exp(-medium.Extinction * stepLength);
        // What the step scatters, less what it takes away itself.
        const vec3 scattered = left * scattering * (1.0 - stepLeft) / medium.Extinction;
        light += scattered * FindSunlight(placeRadius, dot(place, toSun) / placeRadius) / (4.0 * Pi);
        transfer += scattered;
        left *= stepLeft;
    }
    if (HitsGround(radius, direction.y)) {
        light += left * FindGroundLight(dot(normalize(vec3(0.0, radius, 0.0) + rayLength * direction), toSun));
    }
}

void main() {
    const vec2 place = clamp(FromTexelCenters((vec2(gl_GlobalInvocationID.xy) + 0.5) / MultipleScatteringSize, MultipleScatteringSize), 0.0, 1.0);
    const float sunCosine = 2.0 * place.x - 1.0;
    const vec3 toSun = vec3(sqrt(1.0 - sunCosine * sunCosine), sunCosine, 0.0);
    // Not on the very ground: a ray that goes along it would not know on which side it is.
    const float radius = GroundRadius + clamp(place.y * (TopRadius - GroundRadius), 0.001, TopRadius - GroundRadius - 0.001);
    vec3 light = vec3(0.0);
    vec3 transfer = vec3(0.0);
    for (int i = 0; i < DirectionCount; ++i) {
        AddRay(light, transfer, radius, FindDirection(i), toSun);
    }
    light /= float(DirectionCount);
    transfer /= float(DirectionCount);
    imageStore(MultipleScattering, ivec2(gl_GlobalInvocationID.xy), vec4(light / (1.0 - transfer), 1.0));
}
