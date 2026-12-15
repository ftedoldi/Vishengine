#version 460 core

// The meshes in a flat color, for the culling overlay: drawn after PickingVertex.glsl. See Docs/FrustumCullingView.md.

#include "../Common/SceneMaterials.glsl"

in vec2 TexCoord;
flat in uint InstanceIndex;
flat in uint MaterialIndex;

out vec4 FragColor;

layout (binding = 0) uniform sampler2D TextureDiffuse0;

uniform vec3 Color;

void main() {
    const Material material = materials[MaterialIndex];
    float alpha = material.HasTextureDiffuse != 0u ? texture(TextureDiffuse0, TexCoord).a : material.DiffuseColor.a;
    // As in fragment.glsl: the leaves keep their shape.
    if (alpha < 0.1) {
        discard;
    }
    FragColor = vec4(Color, 1.0);
}
