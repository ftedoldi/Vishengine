// What the fog does to the light on its way to the camera. Its density falls with the height, so what it takes away is known without steps: C.
// Wenzel, "Real-Time Atmospheric Effects in Games", 2006; I. Quilez, "Better Fog". RTR, 4th edition, 14.2.1.

#include "../Common/Bindings.h"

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
    const float fall = FogHeightFalloff * way.y;
    const float first = FindFogDensity(height);
    // The mean along the way. Where the density hardly changes the difference has no digits left.
    const float mean = abs(fall) < 1e-2 ? first * (1.0 - 0.5 * fall) : (first - FindFogDensity(height + way.y)) / fall;
    return exp(-FogDensity * length(way) * mean);
}

// The light of the sky behind the fog. Below the horizon it is the one of the horizon, not of the ground: the fog is lit from above. A little
// over it, where the environment map has nothing of the ground.
vec3 FindFogColor(const vec3 direction) {
    return textureLod(EnvironmentMap, vec3(direction.x, max(direction.y, 0.03), direction.z), 0.0).rgb;
}

// The way goes from the camera, at a height, to what sends the light. In the world.
vec3 ApplyFog(const vec3 light, const float cameraHeight, const vec3 way) {
    if (FogDensity <= 0.0) {
        return light;
    }
    return mix(FindFogColor(normalize(way)), light, FindFogTransmittance(cameraHeight, way));
}
