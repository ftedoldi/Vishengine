#version 460 core
#include "../Common/Bindings.h"
#include "../Common/ComputeGroups.h"
#include "../Common/CubeMap.glsl"
#include "EnvironmentConstants.h"
#include "SkyRadiance.glsl"

// Writes the light that comes from each direction in the environment map: an invocation for each texel, on every side.

layout (local_size_x = ImageGroupSize, local_size_y = ImageGroupSize) in;

layout (binding = EnvironmentMapLevelBinding, rgba16f) uniform writeonly imageCube EnvironmentMap;

void main() {
    const ivec3 texel = ivec3(gl_GlobalInvocationID);
    if (texel.x < int(MapSize) && texel.y < int(MapSize)) {
        imageStore(EnvironmentMap, texel, vec4(FindSkyRadiance(normalize(FindCubeDirection(texel, int(MapSize)))), 1.0));
    }
}
