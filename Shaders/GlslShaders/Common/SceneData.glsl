// What GpuScene keeps on the GPU of each instance and of each drawable (a mesh with a material): the same layout as in SceneData.h (std430).

struct InstanceData {
    vec3 WorldPosition;
    uint DrawableID;
    vec4 WorldRotation;
    vec3 WorldScale;
    // A bit for each layer that does not draw it.
    uint HiddenLayers;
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
