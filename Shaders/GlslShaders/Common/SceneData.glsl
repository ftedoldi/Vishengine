// What GpuScene keeps on the GPU of each instance and of each drawable (a mesh with a material): the same layout as in SceneData.h (std430).

struct InstanceData {
    vec4 WorldPositionAndScale;
    vec4 WorldRotation;
    uint DrawableID;
    // A bit for each layer that does not draw it.
    uint HiddenLayers;
    uint Padding0;
    uint Padding1;
};

struct DrawableInfo {
    vec4 BoundsCenter;
    vec4 BoundsExtent;
    uint CommandIndex;
    uint BaseInstance;
    // In the materials of SceneMaterials.glsl.
    uint MaterialIndex;
    uint Padding;
};
