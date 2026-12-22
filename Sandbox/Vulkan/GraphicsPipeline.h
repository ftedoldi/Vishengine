#pragma once

#include "Context.h"

#include <vulkan/vulkan.h>

// The shaders of a draw and all the state it is made with, as one object. OpenGL keeps that state in the context, set by glEnable and
// the like before each draw (Core/Window.cpp:105-109), and has a program for the shaders (Shaders/Shader.cpp).
class GraphicsPipeline {
public:
    // Made to draw into images of colorFormat: with dynamic rendering the pipeline is told the formats it writes, not a render pass.
    // The descriptor set layout says which resources its shaders read.
    GraphicsPipeline(const Context& context, VkDescriptorSetLayout descriptorSetLayout, VkFormat colorFormat);

    ~GraphicsPipeline();

    GraphicsPipeline(const GraphicsPipeline&) = delete("owns the Vulkan objects");

    GraphicsPipeline& operator=(const GraphicsPipeline&) = delete("owns the Vulkan objects");

    GraphicsPipeline(GraphicsPipeline&&) = delete("owns the Vulkan objects");

    GraphicsPipeline& operator=(GraphicsPipeline&&) = delete("owns the Vulkan objects");

#pragma region Getters

    [[nodiscard]] VkPipeline GetHandle() const;

    // What is told to the commands that give the pipeline its resources.
    [[nodiscard]] VkPipelineLayout GetLayout() const;

#pragma endregion

private:
    const Context& _context;

    VkPipelineLayout _layout{};

    VkPipeline _pipeline{};
};
