// The lights of the scene, in the space of the view that is drawn: written by LightBuffer, with the same layout as in SceneLights.h (std140).
// A float after each vec3, so that the C++ structures have no hidden padding.

#include "Bindings.h"
#include "SceneConstants.h"

struct DirectionalLight {
    vec3 Direction;
    float Padding0;
    vec3 Diffuse;
    float Padding1;
    vec3 Specular;
    float Padding2;
};

struct PointLight {
    vec3 Position;
    float Constant;
    vec3 Diffuse;
    float Linear;
    vec3 Specular;
    float Quadratic;
    // Where its cone points, and the cosine of the outer angle. A light that shines everywhere has no direction, and -1.
    vec3 Direction;
    float ConeCosine;
    // How fast it fades at the border of its cone: 1 over the difference of the cosines of the two angles.
    float ConeSharpness;
    float Padding0;
    float Padding1;
    float Padding2;
};

layout (std140, binding = LightsBinding) uniform Lights {
    // From the world to each shadow map: where it is read, from 0 to 1, and the depth to compare.
    mat4 ShadowMatrices[ShadowCascadeCount];
    DirectionalLight DirLights[MaxDirectionalLights];
    PointLight PointLights[MaxPointLights];
    // How large a texel of each shadow map is in the world.
    vec4 ShadowTexelSizes;
    int DirLightCount;
    int PointLightCount;
    // Index in DirLights of the light that casts the shadows, or -1 when there is none.
    int ShadowLightIndex;
};
