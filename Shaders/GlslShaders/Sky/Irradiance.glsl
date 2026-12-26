#ifndef VE_IRRADIANCE_GLSL
#define VE_IRRADIANCE_GLSL

// The light that a surface takes from the sky, for each direction that it faces: nine coefficients of spherical harmonics,
// made by ProjectIrradiance.glsl. R. Ramamoorthi and P. Hanrahan, "An Efficient Representation for Irradiance Environment Maps", 2001; RTR, 4th
// edition, 10.6.1.

#include "../Common/Bindings.h"
#include "EnvironmentConstants.h"

layout (std140, binding = IrradianceBinding) uniform Irradiance {
    // Each is of a polynomial of the normal, in the order of FindIrradiance().
    vec4 Coefficients[CoefficientCount];
};

// What a white surface sends of it: the irradiance divided by pi. The normal is in the world, and of length 1.
vec3 FindIrradiance(const vec3 n) {
    return max(Coefficients[0].rgb + Coefficients[1].rgb * n.y + Coefficients[2].rgb * n.z + Coefficients[3].rgb * n.x + Coefficients[4].rgb * (n.x * n.y) +
                   Coefficients[5].rgb * (n.y * n.z) + Coefficients[6].rgb * (3.0 * n.z * n.z - 1.0) + Coefficients[7].rgb * (n.x * n.z) +
                   Coefficients[8].rgb * (n.x * n.x - n.y * n.y),
               vec3(0.0));
}

// The mean of the light that comes from all the directions.
vec3 FindMeanRadiance() {
    return Coefficients[0].rgb;
}

#endif
