#pragma once

#include "Context.h"

#include <vulkan/vulkan.h>

/**
 * \brief The shaders of a draw, with all the settings that the draw is made with.
 */
class GraphicsPipeline {
public:
    /**
     * \brief Makes the pipeline that draws the triangle. It throws when a shader cannot be read or the pipeline cannot
     *  be made.
     * \param context The device that the pipeline is of. It outlives the pipeline.
     * \param descriptorSetLayout Which resources the shaders read.
     * \param colorFormat The format of the images that are drawn on.
     */
    GraphicsPipeline(const Context& context, VkDescriptorSetLayout descriptorSetLayout, VkFormat colorFormat);

    ~GraphicsPipeline();

    GraphicsPipeline(const GraphicsPipeline&) = delete("owns the Vulkan objects");

    GraphicsPipeline& operator=(const GraphicsPipeline&) = delete("owns the Vulkan objects");

    GraphicsPipeline(GraphicsPipeline&&) = delete("owns the Vulkan objects");

    GraphicsPipeline& operator=(GraphicsPipeline&&) = delete("owns the Vulkan objects");

#pragma region Getters

    /**
     * \brief Gives the Vulkan pipeline.
     * \return The handle. It is valid as long as the object.
     */
    [[nodiscard]] VkPipeline GetHandle() const;

    /**
     * \brief Gives what the commands that hand resources to the shaders ask for.
     * \return The layout. It is valid as long as the object.
     */
    [[nodiscard]] VkPipelineLayout GetLayout() const;

#pragma endregion

private:
    const Context& _context;

    VkPipelineLayout _layout{};

    VkPipeline _pipeline{};
};
