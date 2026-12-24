// How a surface of the scene is lit, for the shaders that draw it: what comes from SceneVertex.glsl, and the light that it sends to the view.

#include "../Common/Bindings.h"
#include "../Common/Camera.glsl"
#include "../Common/Lights.glsl"
#include "../Common/SceneConstants.h"
#include "../Common/SceneMaterials.glsl"
#include "Shadows.glsl"

layout (location = 0) in vec2 TexCoord;
layout (location = 1) in vec3 FragViewPosition;
layout (location = 2) in vec3 NormalViewDirection;
layout (location = 3) in vec3 FragWorldPosition;
layout (location = 4) flat in uint MaterialIndex;

// The texture units: see ScenePassSystem.
layout (binding = TextureDiffuseBinding) uniform sampler2D TextureDiffuse0;
layout (binding = TextureSpecularBinding) uniform sampler2D TextureSpecular0;

vec3 CalculateDirectionalLight(vec3 diffuse, vec3 specular, float shininess, vec3 normal, DirectionalLight light, vec3 viewDirection, float shadow);
vec3 CalculatePointLight(vec3 diffuse, vec3 specular, float shininess, vec3 normal, PointLight light, vec3 viewDirection);

// The color of the surface, linear, and how much of what is behind it hides.
vec4 ReadDiffuse() {
    const Material material = materials[MaterialIndex];
    return material.HasTextureDiffuse != 0u ? texture(TextureDiffuse0, TexCoord) : material.DiffuseColor;
}

// The light that a surface of a color sends to the view.
vec3 Shade(const vec3 diffuse) {
    const Material material = materials[MaterialIndex];
    vec3 specularStrength = material.HasTextureSpecular != 0u ? texture(TextureSpecular0, TexCoord).rgb : material.SpecularColor;
    // The back of a triangle is only drawn for a two-sided material: it is lit from its own side.
    vec3 normal = normalize(gl_FrontFacing ? NormalViewDirection : -NormalViewDirection);
    vec3 viewDirection = normalize(-FragViewPosition);

    vec3 result = vec3(0.0);

    // The shadows are in the world, the rest in the space of the view, which is only turned and moved.
    const mat3 toWorld = transpose(mat3(View));
    for (int i = 0; i < DirLightCount; i++) {
        float shadow = 0.0;
        if (i == ShadowLightIndex) {
            shadow = 1.0 - FindLit(FragWorldPosition, toWorld * normal, toWorld * normalize(-DirLights[i].Direction));
        }
        result += CalculateDirectionalLight(diffuse, specularStrength, 256.0, normal, DirLights[i], viewDirection, shadow);
    }

    for (int i = 0; i < PointLightCount; i++) {
        result += CalculatePointLight(diffuse, specularStrength, 256.0, normal, PointLights[i], viewDirection);
    }

    return result;
}

vec3 CalculateDirectionalLight(vec3 diffuse, vec3 specular, float shininess, vec3 normal, DirectionalLight light, vec3 viewDirection, float shadow) {
    // Since the input light direction is the vector from the light source to the objects
    // we need to get its inverse.
    vec3 lightDir = normalize(-light.Direction);

    float diff = max(dot(normal, lightDir), 0.0);

    // Specular with halfway direction by Blinn
    vec3 halfwayDir = normalize(lightDir + viewDirection);
    float spec = pow(max(dot(normal, halfwayDir), 0.0), shininess);

    if (diff == 0.0) {
        spec = 0.0;
    }

    vec3 totalAmbient  = light.Ambient  * diffuse;
    vec3 totalDiffuse  = light.Diffuse  * diff * diffuse;
    vec3 totalSpecular = light.Specular * spec * specular;

    return totalAmbient + (1.0 - shadow) * (totalDiffuse + totalSpecular);
}

vec3 CalculatePointLight(vec3 diffuse, vec3 specular, float shininess, vec3 normal, PointLight light, vec3 viewDirection) {
    vec3 lightDir = normalize(light.Position - FragViewPosition);

    float diff = max(dot(lightDir, normal), 0.0);

    // Specular with halfway direction by Blinn
    vec3 halfwayDir = normalize(lightDir + viewDirection);
    float spec = pow(max(dot(normal, halfwayDir), 0.0), shininess);

    // Removes the specular contribution if the diffuse contribution is 0.
    if (diff == 0.0) {
        spec = 0.0;
    }

    // Attenuation simulates real light falloff.
    float distance    = length(light.Position - FragViewPosition);
    float attenuation = 1.0 / (light.Constant + light.Linear * distance + light.Quadratic * (distance * distance));

    vec3 totalAmbient  = light.Ambient  * diffuse;
    vec3 totalDiffuse  = light.Diffuse  * diff * diffuse;
    vec3 totalSpecular = light.Specular * spec * specular;

    // Real-Time Rendering, 4th edition, equation 5.18.
    float inCone = clamp((dot(-lightDir, light.Direction) - light.ConeCosine) * light.ConeSharpness, 0.0, 1.0);
    attenuation *= smoothstep(0.0, 1.0, inCone);

    return (totalAmbient + totalDiffuse + totalSpecular) * attenuation;
}
