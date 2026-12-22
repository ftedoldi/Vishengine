#pragma once

#include "Platform/Gpu/GpuFormat.h"

#include <vulkan/vulkan_core.h>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

class GpuDevice;

// What a buffer of vertices holds for each vertex: one attribute, of floats, with nothing between a vertex and the next.
enum class GpuVertexFormat : uint8_t {
    Float2,
    Float3,
};

enum class GpuTopology {
    Triangles,
    Lines,
};

// What a draw pipeline is told that is not in its shaders. The triangles have the front side counter-clockwise, and the side to cull is
// set with GpuCommands::SetCullBackFaces. With a depth format, depth is tested (less) and written.
struct GpuGraphicsState {
    // The attribute that the vertex shader finds at each location: the one of the buffer that GpuCommands::BindVertexBuffer binds at
    // the same number. Only the ones that the shader reads. None: the shader makes the vertices itself.
    std::vector<GpuVertexFormat> VertexBuffers{};
    GpuTopology Topology{GpuTopology::Triangles};
    // The formats of the images it draws on: with dynamic rendering the pipeline is told them, not a render pass.
    std::vector<GpuFormat> ColorFormats{};
    // None: it draws on no depth image, and tests no depth.
    std::optional<GpuFormat> DepthFormat{};
};

// The shaders of a dispatch or a draw, as one object made once. Every pipeline has the same layout: the resources at the numbers of
// Bindings.h and 128 bytes of push constants. OpenGL: a program that is used with glUseProgram.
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
