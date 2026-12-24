#version 460 core
#include "../Common/Bindings.h"

// The shadow of what has holes in its texture, as leaves. Only the depth is written.

#include "../Common/SceneConstants.h"

layout (location = 0) in vec2 TexCoord;

layout (binding = TextureDiffuseBinding) uniform sampler2D TextureDiffuse0;

void main() {
    if (texture(TextureDiffuse0, TexCoord).a < HoleAlpha) {
        discard;
    }
}
