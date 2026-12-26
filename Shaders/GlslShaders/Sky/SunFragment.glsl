#version 460 core
#include "SkyFog.glsl"
#include "SkyRadiance.glsl"
#include "Sunlight.glsl"

// The light of the disk of the sun, and of the sky in front of it.

layout (location = 0) in vec3 Direction;

layout (location = 0) out vec4 FragColor;

// The image of the light has 16 bits: more than this is not a number any more.
const float BrightestLight = 65000.0;

void main() {
    const vec3 direction = normalize(Direction);
    // The irradiance of the sun comes from the few directions of its disk.
    const vec3 disk = SunIrradiance * FindSunlight(GroundRadius + ViewerHeight, direction.y) / (Pi * SunAngularRadius * SunAngularRadius);
    FragColor = vec4(min(ApplyFogToSky(FindSkyRadiance(direction) + disk, direction), vec3(BrightestLight)), 1.0);
}
