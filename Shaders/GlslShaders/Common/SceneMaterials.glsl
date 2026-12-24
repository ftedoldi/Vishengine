// The materials of the batches of GpuScene, by the MaterialIndex of their drawables: the same layout as in SceneData.h (std430).

#include "Bindings.h"
#include "SceneConstants.h"

struct Material {
    vec4 DiffuseColor;
    vec3 SpecularColor;
    // Whether the texture is bound: then it is read instead of the color.
    uint HasTextureDiffuse;
    uint HasTextureSpecular;
    float Opacity;
    uint HasHoles;
    uint Padding;
};

layout (std430, binding = SceneMaterialBinding) readonly buffer MaterialBuffer {
    Material materials[];
};

// Whether nothing is drawn where the color of a material has this alpha.
bool IsHole(const Material material, const float alpha) {
    return material.HasHoles != 0u && alpha < HoleAlpha;
}
