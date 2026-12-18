#include "Bindings.h"

// As DebugLineConstants of LineDrawer.cpp; the binding is PushConstantsBinding of Bindings.h. Vulkan will read the block as push constants.
// Both stages include it: the vertex shader reads Projection, the fragment shader DebugColor.
layout (std140, binding = PushConstantsBinding) uniform PushConstants {
    // From the space of the view to the screen.
    mat4 Projection;
    vec3 DebugColor;
};
