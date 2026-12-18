#include "Bindings.h"

// As ParticleLineConstants of ParticleLineDrawer.cpp; the binding is PushConstantsBinding of Bindings.h. Vulkan will read the block as push
// constants. Both stages include it: the vertex shader reads all but DebugColor, the fragment shader DebugColor. A number takes the
// four bytes after a vec3 (std140).
layout (std140, binding = PushConstantsBinding) uniform PushConstants {
    // From the world to the screen.
    mat4 ViewProjection;
    // Where the origin of the particles is, in the world.
    vec3 Origin;
    // How far from where it was to where it is each particle is drawn.
    float Alpha;
    vec3 DebugColor;
    // 1 for the vertices of the crosses, 0 for the ones of the constraints. A bool has no layout in a block for Vulkan.
    uint AreCrosses;
};
