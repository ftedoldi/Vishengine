#version 460 core
#include "../Common/Bindings.h"

// The meshes in a flat color, for the culling overlay: drawn after PickingVertex.glsl. See Docs/FrustumCullingView.md.

#include "../Common/SceneMaterials.glsl"

layout (location = 0) in vec2 TexCoord;
layout (location = 1) flat in uint InstanceIndex;
layout (location = 2) flat in uint MaterialIndex;

layout (location = 0) out vec4 FragColor;

layout (binding = TextureDiffuseBinding) uniform sampler2D TextureDiffuse0;

// As MaskConstants of CullingOverlay.cpp.
layout (std140, push_constant) uniform PushConstants {
    vec3 Color;
};

void main() {
    const Material material = materials[MaterialIndex];
    float alpha = material.HasTextureDiffuse != 0u ? texture(TextureDiffuse0, TexCoord).a : material.DiffuseColor.a;
    // As in SceneFragment.glsl: the leaves keep their shape.
    if (alpha < 0.1) {
        discard;
    }
    FragColor = vec4(Color, 1.0);
}
