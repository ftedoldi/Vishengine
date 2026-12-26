// The light of the sun inside the air, for a sun that gives an irradiance of 1 outside of it. For the shaders that read the table of the
// transmittance.

#include "Atmosphere.glsl"

layout (binding = TransmittanceBinding) uniform sampler2D Transmittance;

// Zero in the shadow of the planet.
vec3 FindSunlight(const float radius, const float sunCosine) {
    return HitsGround(radius, sunCosine) ? vec3(0.0) : textureLod(Transmittance, FindTransmittancePlace(radius, sunCosine), 0.0).rgb;
}

// What the ground sends up of it, the same in every direction.
vec3 FindGroundLight(const float sunCosine) {
    return GroundAlbedo / Pi * max(sunCosine, 0.0) * FindSunlight(GroundRadius, sunCosine);
}
