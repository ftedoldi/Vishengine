// The camera that draws: CameraBuffer, written for each view before it is drawn (std140, the same order).

#include "Bindings.h"

layout (std140, binding = CameraBinding) uniform Camera {
    mat4 Projection;
    mat4 View;
};
