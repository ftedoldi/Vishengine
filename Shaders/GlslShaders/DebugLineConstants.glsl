#include "Bindings.h"

// As DebugLineConstants of LineDrawer.cpp; the block is the push constants of the pipeline.
// Both stages include it: the vertex shader reads Projection, the fragment shader DebugColor.
layout (std140, push_constant) uniform PushConstants {
    // From the space of the view to the screen.
    mat4 Projection;
    vec3 DebugColor;
};
