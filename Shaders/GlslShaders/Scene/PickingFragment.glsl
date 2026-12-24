#version 460 core
#include "../Common/Bindings.h"

#include "../Common/SceneConstants.h"
#include "../Common/SceneMaterials.glsl"

layout (location = 0) in vec2 TexCoord;
layout (location = 1) flat in uint InstanceIndex;
layout (location = 2) flat in uint MaterialIndex;

// 0 means nothing.
layout (location = 0) out uint Identifier;

layout (binding = TextureDiffuseBinding) uniform sampler2D TextureDiffuse0;

void main() {
    const Material material = materials[MaterialIndex];
    // The view is a pixel of the image at its real size, so the derivatives, and the mipmap level, are the same as in the image.
    float alpha = material.HasTextureDiffuse != 0u ? texture(TextureDiffuse0, TexCoord).a : material.DiffuseColor.a;
    if (alpha < HoleAlpha) {
        discard;
    }
    Identifier = InstanceIndex + 1u;
}
