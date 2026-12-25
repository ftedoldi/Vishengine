#version 460 core
#include "../Common/SceneMaterials.glsl"

layout (location = 0) in vec2 TexCoord;
layout (location = 1) flat in uint InstanceIndex;
layout (location = 2) flat in uint MaterialIndex;

// 0 means nothing.
layout (location = 0) out uint Identifier;

void main() {
    const Material material = materials[MaterialIndex];
    // The view is a pixel of the image at its real size, so the derivatives, and the mipmap level, are the same as in the image.
    if (IsCutOut(material, ReadDiffuse(material, TexCoord).a)) {
        discard;
    }
    Identifier = InstanceIndex + 1u;
}
