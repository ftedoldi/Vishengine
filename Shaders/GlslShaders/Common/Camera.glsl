// The camera that draws: CameraBuffer, written for each view before it is drawn (std140, the same order).
layout (std140, binding = 1) uniform Camera {
    mat4 Projection;
    mat4 View;
};
