#version 460 core
#include "../Common/ComputeGroups.h"
#include "Atmosphere.glsl"

// Writes how much of the light is left when it comes to a height from a direction outside of the air: see Atmosphere.glsl.

layout (local_size_x = ImageGroupSize, local_size_y = ImageGroupSize) in;

layout (binding = SkyTableLevelBinding, rgba16f) uniform writeonly image2D Transmittance;

const int StepCount = 40;

void main() {
    const vec2 ray = FindTransmittanceRay((vec2(gl_GlobalInvocationID.xy) + 0.5) / TransmittanceSize);
    const float radius = ray.x;
    const float cosine = ray.y;
    // Past the ground too: who reads the table knows what the ground hides.
    const float stepLength = (-radius * cosine + sqrt(max(radius * radius * (cosine * cosine - 1.0) + TopRadius * TopRadius, 0.0))) / float(StepCount);
    vec3 depth = vec3(0.0);
    for (int i = 0; i < StepCount; ++i) {
        const float along = (float(i) + 0.5) * stepLength;
        depth += FindMedium(sqrt(radius * radius + along * along + 2.0 * radius * along * cosine)).Extinction * stepLength;
    }
    imageStore(Transmittance, ivec2(gl_GlobalInvocationID.xy), vec4(exp(-depth), 1.0));
}
