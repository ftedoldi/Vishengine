// The light that comes from each direction, whatever the sky is.

#include "Atmosphere.glsl"

layout (binding = SkyViewBinding) uniform sampler2D SkyView;

// The direction is in the world, and of length 1. Without the disk of the sun.
vec3 FindSkyRadiance(const vec3 direction) {
    if (SkyKind == ColorSky) {
        return SkyColor;
    }
    // How far from the sun it is around the vertical. Straight up or down, or with the sun there, every way around is the same.
    const float lengths = length(direction.xz) * length(ToSun.xz);
    const float aroundCosine = lengths > 1e-6 ? dot(direction.xz, ToSun.xz) / lengths : 1.0;
    return SunIrradiance * textureLod(SkyView, FindSkyViewPlace(direction.y, aroundCosine), 0.0).rgb;
}
