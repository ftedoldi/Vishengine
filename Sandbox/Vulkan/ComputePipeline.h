#pragma once

#include "Context.h"

#include <vulkan/vulkan.h>

#include <cstdint>
#include <string_view>

// A compute shader and what it reads: no fixed state, as there is nothing to draw. OpenGL has a program of one shader for it
// (glDispatchCompute, Physics/Gpu/GpuParticleShaders.cpp:14).
class ComputePipeline {
public:
    // shaderFile is the SPIR-V in the Shaders folder. pushConstantBytes is the size of the values that each dispatch gives it.
    ComputePipeline(const Context& context, VkDescriptorSetLayout descriptorSetLayout, std::string_view shaderFile, uint32_t pushConstantBytes);

    ~ComputePipeline();

    ComputePipeline(const ComputePipeline&) = delete("owns the Vulkan objects");

    ComputePipeline& operator=(const ComputePipeline&) = delete("owns the Vulkan objects");

    ComputePipeline(ComputePipeline&&) = delete("owns the Vulkan objects");

    ComputePipeline& operator=(ComputePipeline&&) = delete("owns the Vulkan objects");

#pragma region Getters

    [[nodiscard]] VkPipeline GetHandle() const;

    [[nodiscard]] VkPipelineLayout GetLayout() const;

#pragma endregion

private:
    const Context& _context;

    VkPipelineLayout _layout{};

    VkPipeline _pipeline{};
};
