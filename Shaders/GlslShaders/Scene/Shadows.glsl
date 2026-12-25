// How much of the light that casts the shadows reaches a point. Included after Lights.glsl. See "Shadows" in Docs/Rendering.md.

#include "../Common/Bindings.h"
#include "../Common/DepthRange.h"
#include "../Common/SceneConstants.h"

// Each compares the depths when it is read, and gives how lit the point is.
layout (binding = ShadowMapBinding) uniform sampler2DShadow ShadowMap;
layout (binding = SecondShadowMapBinding) uniform sampler2DShadow SecondShadowMap;
layout (binding = ThirdShadowMapBinding) uniform sampler2DShadow ThirdShadowMap;
layout (binding = FourthShadowMapBinding) uniform sampler2DShadow FourthShadowMap;

// How far the filter reaches, in texels: a surface is lifted as much, or it would cast a shadow on itself.
const float FilterReach = 2.5;

// How far towards the light a surface is moved, in texels: enough for the rounding of the depths.
const float LightOffset = 0.5;

// The level is given: the maps have one, and the derivatives do not exist where the pixels next to each other read different maps.
float ReadShadowMap(const uint cascade, const vec3 place) {
    switch (cascade) {
        case 0u: return textureLod(ShadowMap, place, 0.0);
        case 1u: return textureLod(SecondShadowMap, place, 0.0);
        case 2u: return textureLod(ThirdShadowMap, place, 0.0);
        default: return textureLod(FourthShadowMap, place, 0.0);
    }
}

// The weights and the offsets of the three reads of the filter along an axis, from how far the point is in its texel.
void FindReads(const float inTexel, out vec3 weights, out vec3 offsets) {
    weights = vec3(4.0 - 3.0 * inTexel, 7.0, 1.0 + 3.0 * inTexel);
    offsets = vec3((3.0 - 2.0 * inTexel) / weights.x - 2.0, (3.0 + inTexel) / weights.y, inTexel / weights.z + 2.0);
}

// The mean of 5 x 5 texels, with more weight in the middle, in nine reads that the GPU filters: I. Castano, "Shadow Mapping Summary", 2013,
// as in the "Shadows" sample of M. Pettineo (MIT).
float FilterShadowMap(const uint cascade, const vec3 place) {
    const vec2 texels = place.xy * float(ShadowMapSize);
    const vec2 corner = floor(texels + 0.5);
    const vec2 inTexel = texels + 0.5 - corner;
    vec3 weightsX;
    vec3 offsetsX;
    FindReads(inTexel.x, weightsX, offsetsX);
    vec3 weightsY;
    vec3 offsetsY;
    FindReads(inTexel.y, weightsY, offsetsY);
    float lit = 0.0;
    for (int y = 0; y < 3; ++y) {
        for (int x = 0; x < 3; ++x) {
            const vec2 read = (corner - 0.5 + vec2(offsetsX[x], offsetsY[y])) / float(ShadowMapSize);
            lit += weightsX[x] * weightsY[y] * ReadShadowMap(cascade, vec3(read, place.z));
        }
    }
    return lit / 144.0;
}

// How much of the light reaches a point of a surface: 0 in the shadow, 1 where it is lit. toLight: a direction, as the normal, in the world.
float FindLit(const vec3 position, const vec3 normal, const vec3 toLight) {
    const float cosine = clamp(dot(normal, toLight), 0.0, 1.0);
    const float sine = sqrt(1.0 - cosine * cosine);
    float lit = 0.0;
    float remaining = 1.0;
    // From the finest map that has the point. Near its border the next one takes over, little by little.
    for (uint cascade = 0u; cascade < ShadowCascadeCount && remaining > 0.0; ++cascade) {
        const vec3 offset = (normal * sine * FilterReach + toLight * LightOffset) * ShadowTexelSizes[cascade];
        const vec3 place = (ShadowMatrices[cascade] * vec4(position + offset, 1.0)).xyz;
        const vec2 fromCenter = abs(place.xy * 2.0 - 1.0);
        const float toBorder = 1.0 - max(fromCenter.x, fromCenter.y);
        if (toBorder <= 0.0 || place.z <= FarthestDepth) {
            continue;
        }
        const float share = remaining * smoothstep(0.0, ShadowFade, toBorder);
        lit += share * FilterShadowMap(cascade, place);
        remaining -= share;
    }
    // Beyond all of them there are no shadows.
    return lit + remaining;
}
