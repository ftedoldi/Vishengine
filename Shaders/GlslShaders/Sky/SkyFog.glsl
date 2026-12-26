// The fog in front of the sky, for the shaders that draw it.

#include "../Common/Camera.glsl"
#include "Fog.glsl"

// How far the sky is, for the fog: the air ends after some hundreds of kilometers.
const float SkyDistance = 1e5;

vec3 ApplyFogToSky(const vec3 light, const vec3 direction) {
    const float cameraHeight = -(transpose(mat3(View)) * View[3].xyz).y;
    return ApplyFog(light, cameraHeight, SkyDistance * direction);
}
