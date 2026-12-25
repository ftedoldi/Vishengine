// For the shaders that make a level of a pyramid of DepthPyramids: the farthest of the depths that each of its texels is over. RTR, 4th edition, 19.7.2.

#include "../Common/Bindings.h"
#include "../Common/ComputeGroups.h"
#include "../Common/DepthRange.h"

layout (local_size_x = ImageGroupSize, local_size_y = ImageGroupSize) in;

layout (binding = DepthPyramidLevelBinding, r32f) uniform writeonly image2D Level;

// As ReductionConstants of DepthPyramids.cpp; the block is the push constants of the pipeline.
layout (std140, push_constant) uniform PushConstants {
    // Of what the level is made from, and of the level, in texels.
    ivec2 SourceSize;
    ivec2 LevelSize;
    // The level of the source.
    int SourceLevel;
};

// The first and the last texel of the source that a texel of the level is over, also in part: none is forgotten, whatever the two sizes.
ivec2 FindFirst(const ivec2 texel) {
    return texel * SourceSize / LevelSize;
}

ivec2 FindLast(const ivec2 texel) {
    return ((texel + 1) * SourceSize + LevelSize - 1) / LevelSize - 1;
}

// Of two depths, the one that is further.
float Farther(const float first, const float second) {
    return min(first, second);
}
