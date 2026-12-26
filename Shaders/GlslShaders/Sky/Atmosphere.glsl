#ifndef VE_ATMOSPHERE_GLSL
#define VE_ATMOSPHERE_GLSL

// The air, and the tables that are made from it: what is left of the light on its way (WriteTransmittance.glsl), the light that was scattered
// more than once (WriteMultipleScattering.glsl), and the light that comes from each direction (WriteSkyView.glsl). S. Hillaire, "A Scalable and
// Production Ready Sky and Atmosphere Rendering Technique", 2020. A place is known by its distance from the center of the planet, and a
// direction by the cosine of its angle from the vertical. The distances are in kilometers.

#include "../Common/Bindings.h"
#include "../Common/DepthRange.h"
#include "AtmosphereConstants.h"
#include "Sky.glsl"

const float Pi = 3.14159265358979;

// How much of the light a kilometer of air scatters and takes away.
struct Medium {
    vec3 Rayleigh;
    float Mie;
    vec3 Extinction;
};

Medium FindMedium(const float radius) {
    const float height = max(radius - GroundRadius, 0.0);
    const vec3 rayleigh = vec3(RayleighRed, RayleighGreen, RayleighBlue) * exp(-height / RayleighHeight);
    const float dust = Haze * exp(-height / MieHeight);
    const vec3 ozone = vec3(OzoneRed, OzoneGreen, OzoneBlue) * max(1.0 - abs(height - OzoneHeight) / OzoneHalfWidth, 0.0);
    return Medium(rayleigh, dust * MieScattering, rayleigh + dust * (MieScattering + MieAbsorption) + ozone);
}

// How the light that is scattered spreads, for the cosine of the angle that it turns by.
float FindRayleighPhase(const float cosine) {
    return 3.0 / (16.0 * Pi) * (1.0 + cosine * cosine);
}

// Cornette and Shanks.
float FindMiePhase(const float cosine) {
    const float g = MieAsymmetry;
    return 3.0 / (8.0 * Pi) * (1.0 - g * g) * (1.0 + cosine * cosine) / ((2.0 + g * g) * pow(1.0 + g * g - 2.0 * g * cosine, 1.5));
}

bool HitsGround(const float radius, const float cosine) {
    return cosine < 0.0 && radius * radius * (cosine * cosine - 1.0) + GroundRadius * GroundRadius >= 0.0;
}

// How far a ray goes in the air: to the ground, or to its end.
float FindRayLength(const float radius, const float cosine) {
    if (HitsGround(radius, cosine)) {
        return -radius * cosine - sqrt(radius * radius * (cosine * cosine - 1.0) + GroundRadius * GroundRadius);
    }
    return -radius * cosine + sqrt(max(radius * radius * (cosine * cosine - 1.0) + TopRadius * TopRadius, 0.0));
}

// The middle of the first texel is 0, and the one of the last is 1.
vec2 FromTexelCenters(const vec2 place, const vec2 size) {
    return (place * size - 0.5) / (size - 1.0);
}

vec2 ToTexelCenters(const vec2 place, const vec2 size) {
    return (place * (size - 1.0) + 0.5) / size;
}

// The table of the transmittance has more texels where it changes the most, near the horizon: E. Bruneton and F. Neyret, "Precomputed
// Atmospheric Scattering", 2008, section 4.
const float HorizonAtTop = sqrt(TopRadius * TopRadius - GroundRadius * GroundRadius);
const vec2 TransmittanceSize = vec2(TransmittanceWidth, TransmittanceHeight);

vec2 FindTransmittancePlace(const float radius, const float cosine) {
    const float horizon = sqrt(max(radius * radius - GroundRadius * GroundRadius, 0.0));
    const float toTop = max(-radius * cosine + sqrt(max(radius * radius * (cosine * cosine - 1.0) + TopRadius * TopRadius, 0.0)), 0.0);
    const float shortest = TopRadius - radius;
    return ToTexelCenters(vec2((toTop - shortest) / (horizon + HorizonAtTop - shortest), horizon / HorizonAtTop), TransmittanceSize);
}

// The radius and the cosine of a place of the table.
vec2 FindTransmittanceRay(const vec2 place) {
    const vec2 inside = FromTexelCenters(place, TransmittanceSize);
    const float horizon = HorizonAtTop * inside.y;
    const float radius = sqrt(horizon * horizon + GroundRadius * GroundRadius);
    const float shortest = TopRadius - radius;
    const float toTop = shortest + inside.x * (horizon + HorizonAtTop - shortest);
    const float cosine = toTop == 0.0 ? 1.0 : (HorizonAtTop * HorizonAtTop - horizon * horizon - toTop * toTop) / (2.0 * radius * toTop);
    return vec2(radius, clamp(cosine, -1.0, 1.0));
}

// The table of what was scattered more than once: the cosine of the sun, then the height.
const vec2 MultipleScatteringSize = vec2(MultipleScatteringWidth, MultipleScatteringHeight);

vec2 FindMultipleScatteringPlace(const float radius, const float sunCosine) {
    return ToTexelCenters(vec2(0.5 + 0.5 * sunCosine, clamp((radius - GroundRadius) / (TopRadius - GroundRadius), 0.0, 1.0)), MultipleScatteringSize);
}

// The table of the sky: how far from the sun a direction is around the vertical, then how far above or below the horizon. More texels are near
// the sun and near the horizon. The sky and the ground have a half each, which are not mixed.
const vec2 SkyViewHalf = vec2(SkyViewWidth, SkyViewHeight / 2u);

float FindHorizonAngle() {
    // From the vertical, of the horizon that is seen from the height of the viewer.
    const float radius = GroundRadius + ViewerHeight;
    return Pi - asin(GroundRadius / radius);
}

vec2 FindSkyViewPlace(const float cosine, const float aroundCosine) {
    const float angle = acos(clamp(cosine, -1.0, 1.0));
    const float horizon = FindHorizonAngle();
    const bool isGround = angle > horizon;
    const float fromHorizon = isGround ? (angle - horizon) / (Pi - horizon) : (horizon - angle) / horizon;
    const vec2 inside = ToTexelCenters(vec2(sqrt(0.5 - 0.5 * clamp(aroundCosine, -1.0, 1.0)), sqrt(fromHorizon)), SkyViewHalf);
    return vec2(inside.x, 0.5 * inside.y + (isGround ? 0.5 : 0.0));
}

// The two cosines of a place of the table.
vec2 FindSkyViewRay(const vec2 place) {
    const bool isGround = place.y > 0.5;
    const vec2 inside = FromTexelCenters(vec2(place.x, 2.0 * place.y - (isGround ? 1.0 : 0.0)), SkyViewHalf);
    const float horizon = FindHorizonAngle();
    const float fromHorizon = inside.y * inside.y;
    const float angle = isGround ? horizon + fromHorizon * (Pi - horizon) : horizon - fromHorizon * horizon;
    return vec2(cos(angle), 1.0 - 2.0 * inside.x * inside.x);
}

#endif
