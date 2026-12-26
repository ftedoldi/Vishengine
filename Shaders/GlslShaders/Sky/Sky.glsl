// What the sky of the scene is: for the shaders that draw it, and that find the light that comes from it.

// As SkyData of Sky.h; the block is the push constants of the pipeline.
layout (std140, push_constant) uniform PushConstants {
    // The light from every direction, linear.
    vec3 SkyColor;
};

// The light that comes from a direction of the world, of length 1, without the disk of the sun.
vec3 FindSkyRadiance(const vec3 direction) {
    return SkyColor;
}
