#version 460 core
#include "../Common/SceneConstants.h"
#include "DepthReduction.glsl"

// Makes the first level of a pyramid of DepthPyramids from the depths of a scene, which have several samples in each texel.

layout (binding = DepthPyramidSourceBinding) uniform sampler2DMS Source;

void main() {
    const ivec2 texel = ivec2(gl_GlobalInvocationID.xy);
    if (any(greaterThanEqual(texel, LevelSize))) {
        return;
    }
    const ivec2 first = FindFirst(texel);
    const ivec2 last = FindLast(texel);
    float farthest = NearestDepth;
    for (int y = first.y; y <= last.y; ++y) {
        for (int x = first.x; x <= last.x; ++x) {
            for (int i = 0; i < int(SampleCount); ++i) {
                farthest = Farther(farthest, texelFetch(Source, ivec2(x, y), i).r);
            }
        }
    }
    imageStore(Level, texel, vec4(farthest));
}
