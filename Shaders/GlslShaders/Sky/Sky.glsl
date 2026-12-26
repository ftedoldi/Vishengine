// What the sky of the scene is, for the shaders that make it and that draw it.

#include "SkyKinds.h"

// As SkyData of Sky.h; the block is the push constants of the pipeline.
layout (std140, push_constant) uniform PushConstants {
    // Of a sky of one color: the light from every direction, linear.
    vec3 SkyColor;
    // ColorSky or AtmosphereSky.
    uint SkyKind;
    // Of an atmosphere, from here on: the irradiance that the sun gives outside of the air.
    vec3 SunIrradiance;
    // How much dust there is: 1 on a clear day.
    float Haze;
    // Where the sun is, of length 1.
    vec3 ToSun;
    float Padding;
    // How much of the light the ground sends back, linear.
    vec3 GroundAlbedo;
};
