#include "RenderShaders.h"

#include "Platform/RenderFormats.h"

namespace {

using VE::RenderFormats::Color;
using VE::RenderFormats::Depth;
using VE::RenderFormats::Identifier;

}

RenderShaders::RenderShaders(GpuDevice& device, const std::filesystem::path& spirvDirectory, const std::filesystem::path& cullingShader)
    : Scene{GpuPipeline::Graphics(device, spirvDirectory / "vertex.spv", spirvDirectory / "fragment.spv",
                                  {.VertexLayout = GpuVertexLayout::Meshes, .ColorFormats = {Color}, .DepthFormat = Depth})},
      Shadow{GpuPipeline::Graphics(device, spirvDirectory / "ShadowVertex.spv", spirvDirectory / "EmptyFrag.spv",
                                   {.VertexLayout = GpuVertexLayout::Positions, .DepthFormat = Depth})},
      Culling{GpuPipeline::Compute(device, cullingShader.empty() ? spirvDirectory / "CullInstances.spv" : cullingShader)},
      Picking{GpuPipeline::Graphics(device, spirvDirectory / "PickingVertex.spv", spirvDirectory / "PickingFragment.spv",
                                    {.VertexLayout = GpuVertexLayout::PositionsAndTextureCoords, .ColorFormats = {Identifier}, .DepthFormat = Depth})} {}
