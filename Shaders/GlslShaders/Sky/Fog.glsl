// What the fog does to the light on its way to the camera. Its density falls with the height, so what it takes away is known without steps: C.
// Wenzel, "Real-Time Atmospheric Effects in Games", 2006; I. Quilez, "Better Fog". RTR, 4th edition, 14.2.1.

#include "../Common/Bindings.h"
#include "Irradiance.glsl"

// As FogData of FogBuffer.cpp.
layout (std140, binding = FogBinding) uniform Fog {
    float FogDensity;
    float FogHeight;
    float FogHeightFalloff;
};

layout (binding = EnvironmentMapBinding) uniform samplerCube EnvironmentMap;

// How thick the fog is at a height, as part of its density. Not more than a float can hold.
float FindFogDensity(const float height) {
    return exp(min(FogHeightFalloff * (FogHeight - height), 60.0));
}

// How much of the light is left after a way through the fog, which begins at a height.
float FindFogTransmittance(const float height, const vec3 way) {
    // From the lower end up, where the fog is the thickest: upwards it only gets thinner, and no number grows too much.
    const float fall = FogHeightFalloff * abs(way.y);
    const float thickest = FindFogDensity(min(height, height + way.y));
    // The mean along the way. Where the density hardly changes the difference has no digits left.
    const float mean = thickest * (fall < 1e-2 ? 1.0 - 0.5 * fall : (1.0 - exp(-fall)) / fall);
    return exp(-FogDensity * length(way) * mean);
}

// The light that the fog sends towards the camera. Up to the horizon it is the one of the sky behind it. The ground is not what lights it: the
// more the camera looks down, the more it is the mean of all the light around. A little over the horizon, where the environment map has nothing
// of the ground.
vec3 FindFogColor(const vec3 direction) {
    const float lowest = 0.03;
    const vec2 around = direction.xz / max(length(direction.xz), 1e-4);
    const vec3 behind = textureLod(EnvironmentMap, direction.y > lowest ? direction : vec3(around.x, lowest, around.y), 0.0).rgb;
    return mix(behind, FindMeanRadiance(), max(-direction.y, 0.0));
}

// The way goes from the camera, at a height, to what sends the light. In the world.
vec3 ApplyFog(const vec3 light, const float cameraHeight, const vec3 way) {
    if (FogDensity <= 0.0) {
        return light;
    }
    return mix(FindFogColor(normalize(way)), light, FindFogTransmittance(cameraHeight, way));
}
