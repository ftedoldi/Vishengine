#version 460 core
#include "../Common/Camera.glsl"
#include "Atmosphere.glsl"

// The disk of the sun, as far as a view can see: three vertices for each of its slices, without a buffer. It has triangles, and is not found
// in the shader of the sky, so that its edge is smooth: it is thousands of times as bright as what is around it.

layout (location = 0) out vec3 Direction;

// From the center of the disk to a corner of a slice. Counter-clockwise for who looks at the sun: its back is not drawn.
vec3 FindCorner(const int vertex) {
    const int corner = vertex % 3;
    if (corner == 0) {
        return vec3(0.0);
    }
    const float turn = 2.0 * Pi * float(vertex / 3 + corner - 1) / float(SunSliceCount);
    const vec3 aside = normalize(cross(ToSun, abs(ToSun.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
    return SunAngularRadius * (cos(turn) * aside + sin(turn) * cross(aside, ToSun));
}

void main() {
    Direction = ToSun + FindCorner(gl_VertexIndex);
    // An orthographic camera looks the same way everywhere, and has no place for a sun: the triangles have no size.
    const vec4 clip = Projection[3][3] == 0.0 ? Projection * vec4(mat3(View) * Direction, 1.0) : vec4(0.0, 0.0, 0.0, 1.0);
    gl_Position = vec4(clip.xy, FarthestDepth * clip.w, clip.w);
}
