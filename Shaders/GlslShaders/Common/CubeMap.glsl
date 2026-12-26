// How the sides of a cube map lie, for the shaders that write one: +X, -X, +Y, -Y, +Z and -Z, as Vulkan reads them.

// Where the middle of a texel is seen from the center of the cube: not of length 1. The third number of the texel is its side.
vec3 FindCubeDirection(const ivec3 texel, const int size) {
    const vec2 place = 2.0 * (vec2(texel.xy) + 0.5) / float(size) - 1.0;
    switch (texel.z) {
        case 0:
            return vec3(1.0, -place.y, -place.x);
        case 1:
            return vec3(-1.0, -place.y, place.x);
        case 2:
            return vec3(place.x, 1.0, place.y);
        case 3:
            return vec3(place.x, -1.0, -place.y);
        case 4:
            return vec3(place.x, -place.y, 1.0);
        default:
            return vec3(-place.x, -place.y, -1.0);
    }
}
