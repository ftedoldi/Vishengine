// How a surface of the scene is lit, for the shaders that draw it: what comes from SceneVertex.glsl, and the light that it sends to the view.

#include "../Common/Bindings.h"
#include "../Common/Camera.glsl"
#include "../Common/Lights.glsl"
#include "../Common/SceneConstants.h"
#include "../Common/SceneMaterials.glsl"
#include "../Sky/Fog.glsl"
#include "../Sky/Irradiance.glsl"
#include "Shadows.glsl"

layout (location = 0) in vec2 TexCoord;
layout (location = 1) in vec3 FragViewPosition;
layout (location = 2) in vec3 NormalViewDirection;
layout (location = 3) in vec3 FragWorldPosition;
layout (location = 4) flat in uint MaterialIndex;

layout (binding = TextureSpecularBinding) uniform sampler2D TextureSpecular0;

// The exponent of the highlights: the larger it is, the smaller and the sharper they are.
const float Shininess = 256.0;

// What of a surface the light depends on, in the space of the view.
struct Surface {
    vec3 Diffuse;
    vec3 Specular;
    vec3 Normal;
    vec3 ToView;
};

// The color of the surface, linear, and how much of what is behind it hides.
vec4 ReadDiffuse() {
    return ReadDiffuse(materials[MaterialIndex], TexCoord);
}

// What a surface sends to the view of a light that comes from a direction.
vec3 BlinnPhong(const Surface surface, const vec3 toLight, const vec3 lightDiffuse, const vec3 lightSpecular) {
    const float facing = max(dot(surface.Normal, toLight), 0.0);
    // Nothing shines on a side that the light does not reach.
    const float highlight = facing > 0.0 ? pow(max(dot(surface.Normal, normalize(toLight + surface.ToView)), 0.0), Shininess) : 0.0;
    return lightDiffuse * facing * surface.Diffuse + lightSpecular * highlight * surface.Specular;
}

// lit: how much of the light reaches the surface, from 0 in the shadow to 1.
vec3 ShadeDirectional(const Surface surface, const DirectionalLight light, const float lit) {
    return lit * BlinnPhong(surface, normalize(-light.Direction), light.Diffuse, light.Specular);
}

vec3 ShadePoint(const Surface surface, const PointLight light) {
    const vec3 toLight = light.Position - FragViewPosition;
    const float away = length(toLight);
    const vec3 direction = normalize(toLight);
    const float fading = 1.0 / (light.Constant + light.Linear * away + light.Quadratic * (away * away));
    // Real-Time Rendering, 4th edition, equation 5.18.
    const float inCone = clamp((dot(-direction, light.Direction) - light.ConeCosine) * light.ConeSharpness, 0.0, 1.0);
    return BlinnPhong(surface, direction, light.Diffuse, light.Specular) * fading * smoothstep(0.0, 1.0, inCone);
}

// The light that a surface sends to the view of what comes to it from the sky.
vec3 ShadeAmbient(const Surface surface, const vec3 worldNormal) {
    return FindIrradiance(worldNormal) * surface.Diffuse;
}

// The light that comes to the view from a surface of a color.
vec3 Shade(const vec3 diffuse) {
    const Material material = materials[MaterialIndex];
    // The back of a triangle is only drawn for a two-sided material: it is lit from its own side.
    const Surface surface = Surface(diffuse, material.HasTextureSpecular != 0u ? texture(TextureSpecular0, TexCoord).rgb : material.SpecularColor,
                                    normalize(gl_FrontFacing ? NormalViewDirection : -NormalViewDirection), normalize(-FragViewPosition));

    // The sky and the shadows are in the world, the rest in the space of the view, which is only turned and moved.
    const mat3 toWorld = transpose(mat3(View));
    const vec3 worldNormal = toWorld * surface.Normal;
    vec3 result = ShadeAmbient(surface, worldNormal);
    for (int i = 0; i < DirLightCount; ++i) {
        const float lit = i == ShadowLightIndex ? FindLit(FragWorldPosition, worldNormal, toWorld * normalize(-DirLights[i].Direction)) : 1.0;
        result += ShadeDirectional(surface, DirLights[i], lit);
    }
    for (int i = 0; i < PointLightCount; ++i) {
        result += ShadePoint(surface, PointLights[i]);
    }
    // The rays of an orthographic camera do not meet: each begins beside it.
    const vec3 fromCamera = toWorld * (Projection[3][3] == 0.0 ? FragViewPosition : vec3(0.0, 0.0, FragViewPosition.z));
    return ApplyFog(result, FragWorldPosition.y - fromCamera.y, fromCamera);
}
