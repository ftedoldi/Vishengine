#version 460 core

// The colors of the culling mask over the scene: see-through on the meshes, a halo around them. See Docs/FrustumCullingView.md.

in vec2 TexCoords;

out vec4 FragColor;

layout (binding = 0) uniform sampler2D Mask;
layout (binding = 1) uniform sampler2D Halo;

uniform float FillOpacity;
uniform float HaloOpacity;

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
