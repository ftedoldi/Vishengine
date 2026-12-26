#version 460 core
#include "../Common/Bindings.h"
#include "../Common/ComputeGroups.h"
#include "../Common/CubeMap.glsl"
#include "EnvironmentConstants.h"

// Finds the coefficients of Irradiance.glsl from the environment map, in one group: each invocation adds up some of the texels, then the first
// one adds up what they all found.

layout (local_size_x = GroupSize) in;

layout (binding = EnvironmentMapBinding) uniform samplerCube EnvironmentMap;

layout (std430, binding = IrradianceCoefficientBinding) writeonly buffer CoefficientBuffer { vec4 coefficients[CoefficientCount]; };

// The light times each polynomial, and in the last number the weights.
shared vec4 Sums[GroupSize][CoefficientCount];

// What each sum is multiplied by: the square of the constant of its harmonic, times what the cosine of a surface leaves of its degree (1, 2/3
// and 1/4), times the 4 pi of the whole sphere, because the weights are divided by their sum.
const float Factors[CoefficientCount] = float[](1.0, 2.0, 2.0, 2.0, 3.75, 3.75, 0.3125, 3.75, 0.9375);

float[CoefficientCount] FindPolynomials(const vec3 n) {
    return float[](1.0, n.y, n.z, n.x, n.x * n.y, n.y * n.z, 3.0 * n.z * n.z - 1.0, n.x * n.z, n.x * n.x - n.y * n.y);
}

void AddTexel(inout vec4 sums[CoefficientCount], const uint index) {
    const ivec3 texel = ivec3(index % MapSize, index / MapSize % MapSize, index / (MapSize * MapSize));
    const vec3 toTexel = FindCubeDirection(texel, int(MapSize));
    // How much of the sphere a texel covers, but for a constant: the corners of a side are further, and seen at an angle.
    const float distance = length(toTexel);
    const float weight = 1.0 / (distance * distance * distance);
    const vec3 light = weight * textureLod(EnvironmentMap, toTexel, 0.0).rgb;
    const float polynomials[CoefficientCount] = FindPolynomials(toTexel / distance);
    for (int i = 0; i < CoefficientCount; ++i) {
        sums[i] += vec4(light * polynomials[i], weight);
    }
}

void main() {
    vec4 sums[CoefficientCount];
    for (int i = 0; i < CoefficientCount; ++i) {
        sums[i] = vec4(0.0);
    }
    for (uint index = gl_LocalInvocationIndex; index < 6u * MapSize * MapSize; index += uint(GroupSize)) {
        AddTexel(sums, index);
    }
    Sums[gl_LocalInvocationIndex] = sums;
    barrier();
    if (gl_LocalInvocationIndex != 0u) {
        return;
    }
    for (int i = 0; i < CoefficientCount; ++i) {
        vec4 sum = vec4(0.0);
        for (int invocation = 0; invocation < GroupSize; ++invocation) {
            sum += Sums[invocation][i];
        }
        coefficients[i] = vec4(Factors[i] * sum.rgb / sum.w, 0.0);
    }
}
