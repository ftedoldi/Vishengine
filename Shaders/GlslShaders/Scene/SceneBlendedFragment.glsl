#version 460 core
#include "SceneShading.glsl"

// The blended surfaces, which are added up in any order and put over the rest by CompositeBlendedFragment.glsl: M. McGuire and L. Bavoil,
// "Weighted Blended Order-Independent Transparency", 2013 (listing 4).

// rgb adds up; what is there of the alpha is multiplied by 1 - alpha.
layout (location = 0) out vec4 AccumulatedColor;
layout (location = 1) out vec4 AccumulatedWeight;

// How much a surface counts for the color of a pixel against the others there: the nearer and the more solid it is, the more. Equation 8
// of the paper, for distances from 0.1 to 500.
float FindWeight(const float alpha, const float distance) {
    const float nearby = distance / 10.0;
    const float away = (distance / 200.0) * (distance / 200.0);
    return alpha * clamp(10.0 / (1e-5 + nearby * nearby * nearby + away * away * away), 1e-2, 3e3);
}

void main() {
    const vec4 diffuse = ReadDiffuse();
    const float alpha = diffuse.a * materials[MaterialIndex].Opacity;
    if (alpha <= 0.0) {
        discard;
    }
    const float weight = FindWeight(alpha, -FragViewPosition.z);
    AccumulatedColor = vec4(Shade(diffuse.rgb) * alpha * weight, alpha);
    AccumulatedWeight = vec4(alpha * weight);
}
