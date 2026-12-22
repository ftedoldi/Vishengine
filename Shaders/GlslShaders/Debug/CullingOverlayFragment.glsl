#version 460 core
#include "../Common/Bindings.h"

// The colors of the culling mask over the scene: see-through on the meshes, a halo around them. See Docs/FrustumCullingView.md.

layout (location = 0) in vec2 TexCoords;

layout (location = 0) out vec4 FragColor;

layout (binding = CullingMaskBinding) uniform sampler2D Mask;
layout (binding = CullingHaloBinding) uniform sampler2D Halo;

// As OverlayConstants of CullingOverlay.cpp.
layout (std140, push_constant) uniform PushConstants {
    float FillOpacity;
    float HaloOpacity;
};

void main() {
    const vec4 mask = texture(Mask, TexCoords);
    if (mask.a > 0.0) {
        FragColor = vec4(mask.rgb, FillOpacity);
        return;
    }
    const vec4 halo = texture(Halo, TexCoords);
    if (halo.a <= 0.0) {
        discard;
    }
    // The mask is black where it is empty: the blur darkens the colors as much as it fades them.
    FragColor = vec4(halo.rgb / halo.a, min(halo.a * 2.0, 1.0) * HaloOpacity);
}
