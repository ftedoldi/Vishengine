#pragma once

#include <vulkan/vulkan_core.h>

#include <filesystem>
#include <vector>

class GpuDevice;

// How the vertices of a draw come from the buffers that GpuCommands::BindVertexBuffer binds: the meshes of MeshStore (positions, texture
// coordinates and normals in three buffers), or the first of them only, or the first two, or none (the shader finds them itself). A
// pipeline takes what its shader reads: a layout with more makes the validation layer warn.
enum class GpuVertexLayout {
    None,
    Meshes,
    Positions,
    PositionsAndTextureCoords,
};

enum class GpuTopology {
    Triangles,
    Lines,
};

// What a draw pipeline is told that is not in its shaders. The triangles have the front side counter-clockwise, and the side to cull is
// set with GpuCommands::SetCullBackFaces. With a depth format, depth is tested (less) and written.
struct GpuGraphicsState {
    GpuVertexLayout VertexLayout{GpuVertexLayout::None};
    GpuTopology Topology{GpuTopology::Triangles};
    // The formats of the images it draws on: with dynamic rendering the pipeline is told them, not a render pass.
    std::vector<VkFormat> ColorFormats{};
    VkFormat DepthFormat{VK_FORMAT_UNDEFINED};
};

// The shaders of a dispatch or a draw, as one object made once. Every pipeline has the same layout: the resources at the numbers of
// Bindings.h and 128 bytes of push constants. OpenGL: Shader, a program that is used with glUseProgram.
class GpuPipeline {
public:
    // A compute shader: the SPIR-V in the file, which glslc made when the engine was built. Throws if it cannot be read or used.
    [[nodiscard]] static GpuPipeline Compute(GpuDevice& device, const std::filesystem::path& spirvFile);

    // A vertex shader and a fragment shader: the SPIR-V in the files.
    [[nodiscard]] static GpuPipeline Graphics(GpuDevice& device, const std::filesystem::path& vertexFile, const std::filesystem::path& fragmentFile,
                                              const GpuGraphicsState& state);

    ~GpuPipeline();

    GpuPipeline(const GpuPipeline&) = delete("a pipeline has one owner");

    GpuPipeline& operator=(const GpuPipeline&) = delete("a pipeline has one owner");

    GpuPipeline(GpuPipeline&& other) noexcept;

    GpuPipeline& operator=(GpuPipeline&& other) noexcept;

#pragma region Getters

    [[nodiscard]] VkPipeline GetHandle() const;

    [[nodiscard]] VkPipelineBindPoint GetBindPoint() const;

#pragma endregion

private:
    GpuPipeline(GpuDevice& device, VkPipeline pipeline, VkPipelineBindPoint bindPoint);

    void _retire();

    GpuDevice* _device{nullptr};

    VkPipeline _pipeline{};

    VkPipelineBindPoint _bindPoint{VK_PIPELINE_BIND_POINT_COMPUTE};
};
