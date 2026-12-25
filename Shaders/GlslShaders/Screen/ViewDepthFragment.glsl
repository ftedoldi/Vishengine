#version 460 core
#include "../Common/Bindings.h"
#include "../Common/DepthRange.h"
#include "../Common/SceneConstants.h"

// The depths of the scene, one for each pixel: of the nearest sample, so that what is drawn over the image does not show at the edges of what
// hides it. A mean of two surfaces would be where there is none.

layout (binding = ViewDepthBinding) uniform sampler2DMS SceneDepth;

void main() {
    float nearest = FarthestDepth;
    for (int i = 0; i < int(SampleCount); ++i) {
        nearest = max(nearest, texelFetch(SceneDepth, ivec2(gl_FragCoord.xy), i).r);
    }
    gl_FragDepth = nearest;
}
