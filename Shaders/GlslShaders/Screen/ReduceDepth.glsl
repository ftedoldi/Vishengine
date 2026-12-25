#version 460 core
#include "DepthReduction.glsl"

// Makes a level of a pyramid of DepthPyramids from the one before, or the first from an image with one sample in each texel.

layout (binding = DepthPyramidSourceBinding) uniform sampler2D Source;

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
            farthest = Farther(farthest, texelFetch(Source, ivec2(x, y), SourceLevel).r);
        }
    }
    imageStore(Level, texel, vec4(farthest));
}
