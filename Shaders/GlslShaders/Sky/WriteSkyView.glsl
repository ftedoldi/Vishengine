#version 460 core
#include "../Common/ComputeGroups.h"
#include "Sunlight.glsl"

// Writes the light that comes from each direction of the sky to somebody near the ground, without the disk of the sun, for a sun that gives an
// irradiance of 1 outside of the air. Hillaire 2020, section 5.3.

layout (local_size_x = ImageGroupSize, local_size_y = ImageGroupSize) in;

layout (binding = MultipleScatteringBinding) uniform sampler2D MultipleScattering;

layout (binding = SkyTableLevelBinding, rgba16f) uniform writeonly image2D SkyView;

const int StepCount = 32;

// Everything is turned around the vertical, so that the sun is towards +X.
vec3 FindLight(const vec3 direction, const vec3 toSun) {
    const vec3 viewer = vec3(0.0, GroundRadius + ViewerHeight, 0.0);
    const float rayLength = FindRayLength(viewer.y, direction.y);
    const float sunAngleCosine = dot(direction, toSun);
    const float rayleighPhase = FindRayleighPhase(sunAngleCosine);
    const float miePhase = FindMiePhase(sunAngleCosine);
    vec3 light = vec3(0.0);
    vec3 left = vec3(1.0);
    for (int i = 0; i < StepCount; ++i) {
        // Short steps first: the air is the densest near the ground.
        const vec2 ends = vec2(i, i + 1) / float(StepCount);
        const float stepLength = rayLength * (ends.y * ends.y - ends.x * ends.x);
        const vec3 place = viewer + 0.5 * (ends.x * ends.x + ends.y * ends.y) * rayLength * direction;
        const float radius = length(place);
        const float sunCosine = dot(place, toSun) / radius;
        const Medium medium = FindMedium(radius);
        const vec3 stepLeft = exp(-medium.Extinction * stepLength);
        const vec3 once = (medium.Rayleigh * rayleighPhase + medium.Mie * miePhase) * FindSunlight(radius, sunCosine);
        const vec3 more = (medium.Rayleigh + medium.Mie) * textureLod(MultipleScattering, FindMultipleScatteringPlace(radius, sunCosine), 0.0).rgb;
        light += left * (once + more) * (1.0 - stepLeft) / medium.Extinction;
        left *= stepLeft;
    }
    if (HitsGround(viewer.y, direction.y)) {
        light += left * FindGroundLight(dot(normalize(viewer + rayLength * direction), toSun));
    }
    return light;
}

void main() {
    const vec2 ray = FindSkyViewRay((vec2(gl_GlobalInvocationID.xy) + 0.5) / vec2(SkyViewWidth, SkyViewHeight));
    const float sine = sqrt(max(1.0 - ray.x * ray.x, 0.0));
    const vec3 direction = vec3(sine * ray.y, ray.x, sine * sqrt(max(1.0 - ray.y * ray.y, 0.0)));
    const vec3 toSun = vec3(sqrt(max(1.0 - ToSun.y * ToSun.y, 0.0)), ToSun.y, 0.0);
    imageStore(SkyView, ivec2(gl_GlobalInvocationID.xy), vec4(FindLight(direction, toSun), 1.0));
}
