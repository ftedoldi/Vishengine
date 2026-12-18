#pragma once

#include <vulkan/vulkan.h>

class Context;

// The shaders of a draw and all the state it is made with, as one object. OpenGL keeps that state in the context, set by glEnable and
// the like before each draw (Core/Window.cpp:105-109), and has a program for the shaders (Shaders/Shader.cpp).
class Pipeline {
public:
    // Made to draw into images of colorFormat: with dynamic rendering the pipeline is told the formats it writes, not a render pass.
    Pipeline(const Context& context, VkFormat colorFormat);

    ~Pipeline();

    Pipeline(const Pipeline&) = delete("owns the Vulkan objects");

    Pipeline& operator=(const Pipeline&) = delete("owns the Vulkan objects");

    Pipeline(Pipeline&&) = delete("owns the Vulkan objects");

    Pipeline& operator=(Pipeline&&) = delete("owns the Vulkan objects");

    [[nodiscard]] VkPipeline GetHandle() const;

private:
    const Context& _context;

    // The shaders read nothing from memory yet: the layout is empty.
    VkPipelineLayout _layout{};

    VkPipeline _pipeline{};
};
