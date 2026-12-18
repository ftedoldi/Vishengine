#version 460 core
#include "Bindings.h"

#include "SceneMaterials.glsl"

in vec2 TexCoord;
flat in uint InstanceIndex;
flat in uint MaterialIndex;

// 0 means nothing.
out uint Identifier;

layout (binding = TextureDiffuseBinding) uniform sampler2D TextureDiffuse0;

void main() {
    const Material material = materials[MaterialIndex];
    // The view is a pixel of the image at its real size, so the derivatives, and the mipmap level, are the same as in the image.
    float alpha = material.HasTextureDiffuse != 0u ? texture(TextureDiffuse0, TexCoord).a : material.DiffuseColor.a;
    // As in fragment.glsl.
    if (alpha < 0.1) {
        discard;
    }
    Identifier = InstanceIndex + 1u;
}
