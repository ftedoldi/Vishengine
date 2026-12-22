#pragma once

#include "Platform/Gpu/GpuFormat.h"
#include "Platform/Gpu/VulkanHandles.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

class GpuDevice;

/// @brief What a buffer of vertices holds for each vertex: one attribute, of floats, with nothing between a vertex and the next.
enum class GpuVertexFormat : uint8_t {
    Float2,
    Float3,
};

enum class GpuTopology : uint8_t {
    Triangles,
    Lines,
};

/// @brief What a pipeline is run by: a draw, or a dispatch.
enum class GpuPipelineKind : uint8_t {
    Graphics,
    Compute,
};

/// @brief What a draw pipeline is told that is not in its shaders. The front of a triangle is counter-clockwise.
struct GpuGraphicsState {
    /// @brief The attribute that the vertex shader reads at each location, in the buffer that is bound at the same number.
    std::vector<GpuVertexFormat> VertexBuffers{};
    GpuTopology Topology{GpuTopology::Triangles};
    /// @brief The formats of the images it draws on.
    std::vector<GpuFormat> ColorFormats{};
    /// @brief With one, depth is tested (less) and written.
    std::optional<GpuFormat> DepthFormat{};
};

/// @brief The shaders of a draw or a dispatch. They find their resources at the numbers of Bindings.h, and 128 bytes of push constants.
class GpuPipeline {
public:
    /// @param spirvFile The compiled compute shader. Throws when it cannot be read or used.
    [[nodiscard]] static GpuPipeline Compute(GpuDevice& device, const std::filesystem::path& spirvFile);

    /// @param vertexFile The compiled shaders. Throws when they cannot be read or used.
    [[nodiscard]] static GpuPipeline Graphics(GpuDevice& device, const std::filesystem::path& vertexFile, const std::filesystem::path& fragmentFile,
                                              const GpuGraphicsState& state);

    ~GpuPipeline();

    GpuPipeline(const GpuPipeline&) = delete("a pipeline has one owner");

    GpuPipeline& operator=(const GpuPipeline&) = delete("a pipeline has one owner");

    GpuPipeline(GpuPipeline&& other) noexcept;

    GpuPipeline& operator=(GpuPipeline&& other) noexcept;

#pragma region Getters

    [[nodiscard]] VkPipeline GetHandle() const;

    [[nodiscard]] GpuPipelineKind GetKind() const;

#pragma endregion

private:
    GpuPipeline(GpuDevice& device, VkPipeline pipeline, GpuPipelineKind kind);

    // Lets go of the pipeline, which commands that were recorded may still use.
    void _release();

    GpuDevice* _device{nullptr};

    VE::Vulkan::Unique<VkPipeline> _pipeline{};

    GpuPipelineKind _kind{GpuPipelineKind::Compute};
};
