// The materials of the batches of GpuScene, by the MaterialIndex of their drawables: the same layout as in SceneData.h (std430). And the diffuse
// texture of the one that is drawn, which is bound with it.

#include "Bindings.h"
#include "SceneConstants.h"

struct Material {
    vec4 DiffuseColor;
    vec3 SpecularColor;
    // Whether the texture is bound: then it is read instead of the color.
    uint HasTextureDiffuse;
    uint HasTextureSpecular;
    float Opacity;
    uint IsMasked;
    uint Padding;
};

layout (std430, binding = SceneMaterialBinding) readonly buffer MaterialBuffer {
    Material materials[];
};

layout (binding = TextureDiffuseBinding) uniform sampler2D TextureDiffuse0;

// The color of a material, linear, and how much of what is behind it hides. For the material that is drawn.
vec4 ReadDiffuse(const Material material, const vec2 texCoord) {
    return material.HasTextureDiffuse != 0u ? texture(TextureDiffuse0, texCoord) : material.DiffuseColor;
}

// Whether nothing is drawn where the color of a material has this alpha.
bool IsCutOut(const Material material, const float alpha) {
    return material.IsMasked != 0u && alpha < AlphaCutoff;
}

// How much of a pixel a masked surface covers, from the alpha of its color: from nothing to all of it in one pixel, around the cutoff. For the
// fragment shaders.
float FindCoverage(const float alpha) {
    return clamp((alpha - AlphaCutoff) / max(fwidth(alpha), 1e-4) + 0.5, 0.0, 1.0);
}
