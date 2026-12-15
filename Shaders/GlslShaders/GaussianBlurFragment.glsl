#version 460 core

// One direction of a separable Gaussian blur, 9 taps (LearnOpenGL, Bloom). See Docs/FrustumCullingView.md.

in vec2 TexCoords;

out vec4 FragColor;

layout (binding = 0) uniform sampler2D Image;

// From a tap to the next, in pixels: (1, 0) blurs along x.
uniform vec2 Step;

const float Weights[5] = float[](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);

void main() {
    const vec2 texelStep = Step / vec2(textureSize(Image, 0));
    vec4 sum = texture(Image, TexCoords) * Weights[0];
    for (int i = 1; i < 5; ++i) {
        sum += texture(Image, TexCoords + texelStep * float(i)) * Weights[i];
        sum += texture(Image, TexCoords - texelStep * float(i)) * Weights[i];
    }
    FragColor = sum;
}
