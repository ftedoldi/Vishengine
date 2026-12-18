#pragma once

#include <vulkan/vulkan_core.h>

#include <filesystem>

class GpuDevice;

// The shaders of a dispatch or a draw, as one object made once. Every pipeline has the same layout: the resources at the numbers of
// Bindings.h and 128 bytes of push constants. OpenGL: Shader, a program that is used with glUseProgram.
class GpuPipeline {
public:
    // A compute shader: the SPIR-V in the file, which glslc made when the engine was built. Throws if it cannot be read or used.
    [[nodiscard]] static GpuPipeline Compute(GpuDevice& device, const std::filesystem::path& spirvFile);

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
