#version 460 core
#include "../Common/Bindings.h"
#include "../Common/Camera.glsl"
#include "../Common/ComputeGroups.h"
#include "../Common/DepthRange.h"
#include "../Common/Quaternion.glsl"
#include "../Common/SceneConstants.h"
#include "../Common/SceneData.glsl"

// Finds the instances that a view draws: the ones in a frustum that its layer shows and that, in two phases, are not hidden behind the
// others. Each one is appended to the visible instances of its drawable (a mesh with a material), and counted in the draw command of its
// drawable. See GpuScene, and "What is hidden" in Docs/Rendering.md. The two phases: U. Haar and S. Aaltonen, "GPU-Driven Rendering
// Pipelines", 2015, with what was visible kept for each instance as in niagara by A. Kapoulkine.

layout (local_size_x = GroupSize) in;

struct DrawCommand {
    uint IndexCount;
    uint InstanceCount;
    uint FirstIndex;
    int BaseVertex;
    uint BaseInstance;
};

// As VE::Mesh::BoundsData.
struct MeshBounds {
    vec4 Min;
    vec4 Max;
};

layout (std430, binding = SceneInstanceBinding) readonly buffer InstanceBuffer { InstanceData instances[]; };
layout (std430, binding = SceneDrawableInfoBinding) readonly buffer DrawableInfoBuffer { DrawableInfo drawableInfos[]; };
layout (std430, binding = SceneMeshBoundsBinding) readonly buffer MeshBoundsBuffer { MeshBounds meshBounds[]; };

layout (std430, binding = SceneVisibleInstanceBinding) writeonly buffer VisibleInstanceBuffer { uint visibleInstances[]; };
layout (std430, binding = SceneCommandBinding) buffer CommandBuffer { DrawCommand commands[]; };

// Only in two phases: whether each instance was visible in the last frame, and what the late phase alone found.
layout (std430, binding = SceneVisibilityBinding) buffer VisibilityBuffer { uint visibility[]; };
layout (std430, binding = SceneLateInstanceBinding) writeonly buffer LateInstanceBuffer { uint lateInstances[]; };
layout (std430, binding = SceneLateCommandBinding) buffer LateCommandBuffer { DrawCommand lateCommands[]; };

// Only in the late phase: the farthest depths of what the early one drew.
layout (binding = DepthPyramidBinding) uniform sampler2D DepthPyramid;

// As CullConstants of GpuScene.cpp; the block is the push constants of the pipeline.
layout (std140, push_constant) uniform PushConstants {
    // Normal and distance, pointing inwards.
    vec4 Planes[6];
    uint InstanceCount;
    // The bit of the layer of the view.
    uint LayerBit;
    // SinglePhase, EarlyPhase or LatePhase.
    uint Phase;
};

// How much nearer than it is a box is taken to be, as a part of its depth and as a depth: it has the depth of what is in it, and must not
// be hidden by it for a rounding.
const float DepthTolerance = 1e-4;
const float SmallestDepthTolerance = 5e-7;

// How far around itself a box is looked for, in texels of the pyramid: the GPU rounds where the vertices are.
const float PlaceTolerance = 0.01;

// A box in the world: its center, and half of each of its sides.
struct WorldBox {
    vec3 Center;
    vec3 HalfSides[3];
};

WorldBox FindBox(const InstanceData instance, const MeshBounds bounds) {
    const vec3 center = 0.5 * (bounds.Min.xyz + bounds.Max.xyz) * instance.WorldScale;
    const vec3 extent = 0.5 * (bounds.Max.xyz - bounds.Min.xyz) * abs(instance.WorldScale);
    return WorldBox(Rotate(instance.WorldRotation, center) + instance.WorldPosition,
                    vec3[](Rotate(instance.WorldRotation, vec3(extent.x, 0.0, 0.0)), Rotate(instance.WorldRotation, vec3(0.0, extent.y, 0.0)),
                           Rotate(instance.WorldRotation, vec3(0.0, 0.0, extent.z))));
}

bool IsInFrustum(const WorldBox box) {
    const vec3 extent = abs(box.HalfSides[0]) + abs(box.HalfSides[1]) + abs(box.HalfSides[2]);
    for (int i = 0; i < 6; ++i) {
        // Distance of the corner of the box that is the most inside.
        if (dot(Planes[i].xyz, box.Center) + dot(abs(Planes[i].xyz), extent) + Planes[i].w < 0.0) {
            return false;
        }
    }
    return true;
}

// Whether all that the view shows where a box is stands in front of it. For the camera that is set. RTR, 4th edition, 19.7.2.
bool IsHidden(const WorldBox box) {
    vec2 lowest = vec2(1.0);
    vec2 highest = vec2(0.0);
    float nearest = FarthestDepth;
    for (int corner = 0; corner < 8; ++corner) {
        const vec3 side = vec3((corner & 1) != 0 ? 1.0 : -1.0, (corner & 2) != 0 ? 1.0 : -1.0, (corner & 4) != 0 ? 1.0 : -1.0);
        const vec4 clip = ToClip(box.Center + side.x * box.HalfSides[0] + side.y * box.HalfSides[1] + side.z * box.HalfSides[2]);
        // Nearer than the view begins: nothing is in front of it.
        if (clip.w <= 0.0 || clip.z > clip.w) {
            return false;
        }
        // The rows of an image go down.
        const vec2 place = clip.xy / clip.w * vec2(0.5, -0.5) + 0.5;
        lowest = min(lowest, place);
        highest = max(highest, place);
        nearest = max(nearest, clip.z / clip.w);
    }
    const vec2 tolerance = PlaceTolerance / vec2(textureSize(DepthPyramid, 0));
    lowest = clamp(lowest - tolerance, 0.0, 1.0);
    highest = clamp(highest + tolerance, 0.0, 1.0);

    // At the level where the box is at most four texels wide, it is over five of them at the most along each side.
    const vec2 texels = (highest - lowest) * vec2(textureSize(DepthPyramid, 0));
    const int level = clamp(int(ceil(log2(max(texels.x, texels.y)))) - 2, 0, textureQueryLevels(DepthPyramid) - 1);
    const ivec2 size = textureSize(DepthPyramid, level);
    const ivec2 first = min(ivec2(lowest * vec2(size)), size - 1);
    const ivec2 last = min(ivec2(highest * vec2(size)), size - 1);
    float farthest = NearestDepth;
    for (int y = first.y; y <= last.y; ++y) {
        for (int x = first.x; x <= last.x; ++x) {
            farthest = min(farthest, texelFetch(DepthPyramid, ivec2(x, y), level).r);
        }
    }
    return nearest * (1.0 + DepthTolerance) + SmallestDepthTolerance < farthest;
}

// Whether a view shows an instance, as far as this phase knows.
bool IsVisible(const InstanceData instance, const DrawableInfo drawable) {
    if ((instance.HiddenLayers & LayerBit) != 0u || drawable.CommandIndex == NoCommand) {
        return false;
    }
    const WorldBox box = FindBox(instance, meshBounds[drawable.MeshIndex]);
    return IsInFrustum(box) && (Phase != LatePhase || !IsHidden(box));
}

void main() {
    const uint index = gl_GlobalInvocationID.x;
    if (index >= InstanceCount) {
        return;
    }
    const bool wasVisible = Phase != SinglePhase && visibility[index] != 0u;
    if (Phase == EarlyPhase && !wasVisible) {
        return;
    }
    const DrawableInfo drawable = drawableInfos[instances[index].DrawableID];
    const bool isVisible = IsVisible(instances[index], drawable);
    if (Phase == LatePhase) {
        visibility[index] = isVisible ? 1u : 0u;
    }
    // What was visible was drawn by the early phase, if it is in the frustum.
    if (!isVisible || (Phase == LatePhase && wasVisible)) {
        return;
    }
    visibleInstances[drawable.BaseInstance + atomicAdd(commands[drawable.CommandIndex].InstanceCount, 1u)] = index;
    if (Phase == LatePhase) {
        lateInstances[drawable.BaseInstance + atomicAdd(lateCommands[drawable.CommandIndex].InstanceCount, 1u)] = index;
    }
}
