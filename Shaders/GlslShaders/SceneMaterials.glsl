// The materials of the batches of GpuScene, by the MaterialIndex of their drawables: the same layout as in GpuScene.cpp (std430).

struct Material {
    vec4 DiffuseColor;
    vec3 SpecularColor;
    // Whether the texture is bound: then it is read instead of the color.
    uint HasTextureDiffuse;
    uint HasTextureSpecular;
    uint Padding0;
    uint Padding1;
    uint Padding2;
};

layout (std430, binding = 4) readonly buffer MaterialBuffer {
    Material materials[];
};
