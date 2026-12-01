#version 460 core

in vec2 TexCoord;
flat in uint InstanceIndex;

// 0 means nothing.
out uint Identifier;

uniform sampler2D TextureDiffuse0;
uniform bool HasTextureDiffuse;
uniform vec4 DiffuseColor;

void main() {
    // The view is a pixel of the image at its real size, so the derivatives, and the mipmap level, are the same as in the image.
    float alpha = HasTextureDiffuse ? texture(TextureDiffuse0, TexCoord).a : DiffuseColor.a;
    // As in fragment.glsl.
    if (alpha < 0.1) {
        discard;
    }
    Identifier = InstanceIndex + 1u;
}
