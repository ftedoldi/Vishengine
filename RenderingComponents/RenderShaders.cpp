#include "RenderShaders.h"

#include "AssetStores/MeshStore.h"
#include "RenderingComponents/RenderFormats.h"
#include "Shaders/GlslShaders/Common/SceneConstants.h"

#include <cstddef>
#include <vector>

namespace {

using VE::RenderFormats::Color;
using VE::RenderFormats::Depth;
using VE::RenderFormats::Identifier;
using VE::RenderFormats::Light;
using VE::RenderFormats::Weight;
using VE::Scene::SampleCount;

// The first buffers of the meshes, for a shader that reads only them: the positions, then the texture coordinates, then the normals.
std::vector<GpuVertexFormat> MeshBuffers(const std::size_t count) {
    return {VE::Mesh::VertexFormats.begin(), VE::Mesh::VertexFormats.begin() + count};
}

}

RenderShaders::RenderShaders(GpuDevice& device, const std::filesystem::path& spirvDirectory, const std::filesystem::path& cullingShader)
    : Scene{GpuPipeline::Graphics(device, spirvDirectory / "SceneVertex.spv", spirvDirectory / "SceneFragment.spv",
                                  {.VertexBuffers = MeshBuffers(3), .ColorFormats = {Light}, .DepthFormat = Depth, .Samples = SampleCount})},
      SceneMasked{GpuPipeline::Graphics(device, spirvDirectory / "SceneVertex.spv", spirvDirectory / "SceneMaskedFragment.spv",
                                       {.VertexBuffers = MeshBuffers(3), .ColorFormats = {Light}, .DepthFormat = Depth, .Samples = SampleCount, .AlphaToCoverage = true})},
      Shadow{GpuPipeline::Graphics(device, spirvDirectory / "ShadowVertex.spv", spirvDirectory / "EmptyFragment.spv",
                                   {.VertexBuffers = MeshBuffers(1), .DepthFormat = Depth})},
      ShadowMasked{GpuPipeline::Graphics(device, spirvDirectory / "ShadowMaskedVertex.spv", spirvDirectory / "ShadowMaskedFragment.spv",
                                        {.VertexBuffers = MeshBuffers(2), .DepthFormat = Depth})},
      Picking{GpuPipeline::Graphics(device, spirvDirectory / "PickingVertex.spv", spirvDirectory / "PickingFragment.spv",
                                    {.VertexBuffers = MeshBuffers(2), .ColorFormats = {Identifier}, .DepthFormat = Depth})},
      // Three vertices that cover the image, without buffers of vertices.
      ToneMapping{GpuPipeline::Graphics(device, spirvDirectory / "FullScreenVertex.spv", spirvDirectory / "ToneMappingFragment.spv", {.ColorFormats = {Color}})},
      ViewDepth{GpuPipeline::Graphics(device, spirvDirectory / "FullScreenVertex.spv", spirvDirectory / "ViewDepthFragment.spv", {.DepthFormat = Depth})},
      SceneBlended{GpuPipeline::Graphics(device, spirvDirectory / "SceneVertex.spv", spirvDirectory / "SceneBlendedFragment.spv",
                                         {.VertexBuffers = MeshBuffers(3), .ColorFormats = {Light, Weight}, .DepthFormat = Depth, .Blending = GpuBlending::Accumulate,
                                          .WritesDepth = false, .Samples = SampleCount})},
      CompositeBlended{GpuPipeline::Graphics(device, spirvDirectory / "FullScreenVertex.spv", spirvDirectory / "CompositeBlendedFragment.spv",
                                          {.ColorFormats = {Light}, .Blending = GpuBlending::Alpha, .Samples = SampleCount})},
      Culling{GpuPipeline::Compute(device, cullingShader.empty() ? spirvDirectory / "CullInstances.spv" : cullingShader)},
      Instancing{GpuPipeline::Compute(device, spirvDirectory / "WriteInstances.spv")},
      Lines{GpuPipeline::Graphics(device, spirvDirectory / "LineVertex.spv", spirvDirectory / "LineFragment.spv",
                                  {.VertexBuffers = {GpuVertexFormat::Float3}, .Topology = GpuTopology::Lines, .ColorFormats = {Color}, .DepthFormat = Depth})},
      // Without buffers of vertices: the shader finds the ends of a line from the number of the vertex.
      ParticleLines{GpuPipeline::Graphics(device, spirvDirectory / "ParticleLinesVertex.spv", spirvDirectory / "LineFragment.spv",
                                          {.Topology = GpuTopology::Lines, .ColorFormats = {Color}, .DepthFormat = Depth})},
      CullingMask{GpuPipeline::Graphics(device, spirvDirectory / "PickingVertex.spv", spirvDirectory / "CullingMaskFragment.spv",
                                        {.VertexBuffers = MeshBuffers(2), .ColorFormats = {Color}, .DepthFormat = Depth})},
      GaussianBlur{GpuPipeline::Graphics(device, spirvDirectory / "FullScreenVertex.spv", spirvDirectory / "GaussianBlurFragment.spv", {.ColorFormats = {Color}})},
      CullingOverlay{GpuPipeline::Graphics(device, spirvDirectory / "FullScreenVertex.spv", spirvDirectory / "CullingOverlayFragment.spv",
                                           {.ColorFormats = {Color}, .Blending = GpuBlending::Alpha})} {}
