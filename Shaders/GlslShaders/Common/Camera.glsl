// The camera that draws: CameraBuffer, written for each view before it is drawn (std140, the same order).

#include "Bindings.h"

layout (std140, binding = CameraBinding) uniform Camera {
    mat4 Projection;
    mat4 View;
};

// Where a point of the world is in clip space. The shaders whose depths must be the same to the last bit all call it, with an invariant
// gl_Position.
vec4 ToClip(const vec3 worldPosition) {
    return Projection * (View * vec4(worldPosition, 1.0));
}
