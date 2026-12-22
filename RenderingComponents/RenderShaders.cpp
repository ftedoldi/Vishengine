#include "RenderShaders.h"

#include "AssetStores/MeshStore.h"
#include "RenderingComponents/RenderFormats.h"

#include <cstddef>
#include <vector>

namespace {

using VE::RenderFormats::Color;
using VE::RenderFormats::Depth;
using VE::RenderFormats::Identifier;

// The first buffers of the meshes, for a shader that reads only them: the positions, then the texture coordinates, then the normals.
std::vector<GpuVertexFormat> MeshBuffers(const std::size_t count) {
    return {VE::Mesh::VertexFormats.begin(), VE::Mesh::VertexFormats.begin() + count};
}

}

RenderShaders::RenderShaders(GpuDevice& device, const std::filesystem::path& spirvDirectory, const std::filesystem::path& cullingShader)
    : Scene{GpuPipeline::Graphics(device, spirvDirectory / "vertex.spv", spirvDirectory / "fragment.spv",
                                  {.VertexBuffers = MeshBuffers(3), .ColorFormats = {Color}, .DepthFormat = Depth})},
      Shadow{GpuPipeline::Graphics(device, spirvDirectory / "ShadowVertex.spv", spirvDirectory / "EmptyFrag.spv",
                                   {.VertexBuffers = MeshBuffers(1), .DepthFormat = Depth})},
      Culling{GpuPipeline::Compute(device, cullingShader.empty() ? spirvDirectory / "CullInstances.spv" : cullingShader)},
      Picking{GpuPipeline::Graphics(device, spirvDirectory / "PickingVertex.spv", spirvDirectory / "PickingFragment.spv",
                                    {.VertexBuffers = MeshBuffers(2), .ColorFormats = {Identifier}, .DepthFormat = Depth})} {}
