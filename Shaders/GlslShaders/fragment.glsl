#version 460 core

#define MAX_DIR_LIGHTS 4
#define MAX_POINT_LIGHTS 16

struct DirectionalLight {
    vec3 Direction;

    vec3 Ambient;
    vec3 Diffuse;
    vec3 Specular;
};

struct PointLight {
    vec3 Position;
    vec3 Ambient;
    vec3 Diffuse;
    vec3 Specular;

    float Constant;
    float Linear;
    float Quadratic;
};

uniform int NumDirLights;
uniform int NumPointLights;

uniform DirectionalLight dirLights[MAX_DIR_LIGHTS];
uniform PointLight pointLights[MAX_POINT_LIGHTS];

in vec2 TexCoord;
in vec3 FragViewPosition;
in vec3 NormalViewDirection;
in vec4 FragLightSpacePosition;

out vec4 FragColor;

uniform sampler2D TextureDiffuse0;
uniform sampler2D TextureSpecular0;
// Depth comparison sampler: texture() returns how lit the fragment is (1 = fully lit).
uniform sampler2DShadow ShadowMap;

uniform bool HasTextureDiffuse;
uniform bool HasTextureSpecular;
// Index in dirLights of the light rendered into ShadowMap, or -1 when there is none.
uniform int ShadowLightIndex;

uniform vec4 DiffuseColor;
uniform vec3 SpecularColor;

vec3 CalculateDirectionalLight(vec4 diffuse, vec3 specular, float shininess, vec3 normal, DirectionalLight light, vec3 viewDirection, float shadow);
vec3 CalculatePointLight(vec3 diffuse, vec3 specular, float shininess, vec3 normal, PointLight light, vec3 viewDirection);
float ShadowCalculation(vec4 lightSpacePos, vec3 normal, vec3 lightDir);

void main() {
    vec4 diffuseStrength = HasTextureDiffuse ? texture(TextureDiffuse0, TexCoord).rgba : DiffuseColor;
    if (diffuseStrength.a < 0.1) {
        discard;
    }

    vec3 specularStrength = HasTextureSpecular ? texture(TextureSpecular0, TexCoord).rgb : SpecularColor;
    // The back of a triangle is only drawn for a two-sided material: it is lit from its own side.
    vec3 normal = normalize(gl_FrontFacing ? NormalViewDirection : -NormalViewDirection);
    vec3 viewDirection = normalize(-FragViewPosition);

    vec3 result = vec3(0.0);

    for (int i = 0; i < NumDirLights; i++) {
        float shadow = 0.0;
        if (i == ShadowLightIndex) {
            shadow = ShadowCalculation(FragLightSpacePosition, normal, normalize(-dirLights[i].Direction));
        }
        result += CalculateDirectionalLight(diffuseStrength, specularStrength, 256.0, normal, dirLights[i], viewDirection, shadow);
    }

    for (int i = 0; i < NumPointLights; i++) {
        result += CalculatePointLight(diffuseStrength.rgb, specularStrength, 256.0, normal, pointLights[i], viewDirection);
    }

    FragColor = vec4(result, diffuseStrength.a);
}

vec3 CalculateDirectionalLight(vec4 diffuse, vec3 specular, float shininess, vec3 normal, DirectionalLight light, vec3 viewDirection, float shadow) {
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

    vec3 totalAmbient  = light.Ambient  * diffuse.rgb;
    vec3 totalDiffuse  = light.Diffuse  * diff * diffuse.rgb;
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

    return (totalAmbient + totalDiffuse + totalSpecular) * attenuation;
}

float ShadowCalculation(vec4 lightSpacePos, vec3 normal, vec3 lightDir) {
    vec3 projCoords = lightSpacePos.xyz / lightSpacePos.w;
    projCoords = projCoords * 0.5 + 0.5;

    // Beyond the light's far plane: not in shadow. Outside the map's x/y range the sampler's border (depth 1) keeps it lit.
    if (projCoords.z > 1.0) {
        return 0.0;
    }

    float currentDepth = projCoords.z;
    float bias = max(0.005 * (1.0 - dot(normal, lightDir)), 0.0005);

    // 3x3 PCF; each tap is itself a hardware-filtered 2x2 comparison.
    float lit = 0.0;
    vec2 texelSize = 1.0 / vec2(textureSize(ShadowMap, 0));
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            lit += texture(ShadowMap, vec3(projCoords.xy + vec2(x, y) * texelSize, currentDepth - bias));
        }
    }
    return 1.0 - lit / 9.0;
}