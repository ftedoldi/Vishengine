#pragma once

#include "RenderingComponents/RenderContext.h"

// Sends the changes of the scene to the GPU. (GpuScene notices them by itself, through the registry signals.)
// reads: Mesh, Material, WorldTransform
// writes: GpuScene (GPU)
namespace GpuSceneSystem {

void Update(RenderContext& context);

}
