#pragma once

#include "Context.h"

#include <vulkan/vulkan.h>

#include <cstdint>
#include <string_view>

/**
 * \brief A compute shader that is ready to run, with what it reads.
 */
class ComputePipeline {
public:
    /**
     * \brief Makes the pipeline of a shader. It throws when the shader cannot be read or the pipeline cannot be made.
     * \param context The device that the pipeline is of. It outlives the pipeline.
     * \param descriptorSetLayout Which resources the shader reads.
     * \param shaderFile The name of the SPIR-V file, in the folder of the shaders.
     * \param pushConstantBytes The size of the values that each dispatch gives to the shader, in bytes.
     */
    ComputePipeline(const Context& context, VkDescriptorSetLayout descriptorSetLayout, std::string_view shaderFile, uint32_t pushConstantBytes);

    ~ComputePipeline();

    ComputePipeline(const ComputePipeline&) = delete("owns the Vulkan objects");

    ComputePipeline& operator=(const ComputePipeline&) = delete("owns the Vulkan objects");

    ComputePipeline(ComputePipeline&&) = delete("owns the Vulkan objects");

    ComputePipeline& operator=(ComputePipeline&&) = delete("owns the Vulkan objects");

#pragma region Getters

    /**
     * \brief Gives the Vulkan pipeline.
     * \return The handle. It is valid as long as the object.
     */
    [[nodiscard]] VkPipeline GetHandle() const;

    /**
     * \brief Gives what the commands that hand resources and values to the shader ask for.
     * \return The layout. It is valid as long as the object.
     */
    [[nodiscard]] VkPipelineLayout GetLayout() const;

#pragma endregion

private:
    const Context& _context;

    VkPipelineLayout _layout{};

    VkPipeline _pipeline{};
};
