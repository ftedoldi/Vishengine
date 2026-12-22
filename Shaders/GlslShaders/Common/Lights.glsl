// The lights of a lit pass, in the space of its view: written by ScenePassSystem, with the same layout (std140). A float after
// each vec3, so that the C++ structures have no hidden padding.

#include "Bindings.h"

#define MAX_DIR_LIGHTS 4
#define MAX_POINT_LIGHTS 16

struct DirectionalLight {
    vec3 Direction;
    float Padding0;
    vec3 Ambient;
    float Padding1;
    vec3 Diffuse;
    float Padding2;
    vec3 Specular;
    float Padding3;
};

struct PointLight {
    vec3 Position;
    float Constant;
    vec3 Ambient;
    float Linear;
    vec3 Diffuse;
    float Quadratic;
    vec3 Specular;
    float Padding;
};

layout (std140, binding = LightsBinding) uniform Lights {
    // From the world to the shadow map.
    mat4 LightSpaceMatrix;
    DirectionalLight DirLights[MAX_DIR_LIGHTS];
    PointLight PointLights[MAX_POINT_LIGHTS];
    int DirLightCount;
    int PointLightCount;
    // Index in DirLights of the light rendered into ShadowMap, or -1 when there is none.
    int ShadowLightIndex;
};
