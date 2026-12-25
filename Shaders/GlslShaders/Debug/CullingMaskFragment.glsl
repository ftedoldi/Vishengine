#version 460 core

// The meshes in a flat color, for the culling overlay: drawn after PickingVertex.glsl. See Docs/Rendering.md.

#include "../Common/SceneMaterials.glsl"

layout (location = 0) in vec2 TexCoord;
layout (location = 1) flat in uint InstanceIndex;
layout (location = 2) flat in uint MaterialIndex;

layout (location = 0) out vec4 FragColor;

// As MaskConstants of CullingOverlay.cpp.
layout (std140, push_constant) uniform PushConstants {
    vec3 Color;
};

void main() {
    const Material material = materials[MaterialIndex];
    if (IsCutOut(material, ReadDiffuse(material, TexCoord).a)) {
        discard;
    }
    FragColor = vec4(Color, 1.0);
}
