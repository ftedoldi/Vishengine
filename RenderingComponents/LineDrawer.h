#pragma once

#include "Coordinates/Transform.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuPipeline.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <span>
#include <vector>

class GpuDevice;
class LineDrawer;

// The lines of one draw of a LineDrawer, made by its BeginBatch(). Accumulates geometry in world space and flushes on destruction.
// Do not create nested batches.
class LineBatch {
public:
    // drawer draws the lines when the batch is flushed, and outlives it.
    LineBatch(const LineDrawer& drawer, const Transform& cameraViewTransform, const glm::mat4& projectionMatrix, glm::vec3 color);

    ~LineBatch();

    // The batch moved from draws nothing more.
    LineBatch(LineBatch&& other) noexcept;

    LineBatch(const LineBatch&) = delete;

    LineBatch& operator=(const LineBatch&) = delete;

    LineBatch& operator=(LineBatch&&) = delete("it would drop the lines not drawn yet: make a new batch");

#pragma region Drawing

    void AddLine(glm::vec3 startWorld, glm::vec3 endWorld);

    void AddSphere(glm::vec3 centerWorld, float radius, uint32_t segments = 16);

    void AddBox(glm::vec3 minWorld, glm::vec3 maxWorld);

    // Manually flush before destruction (rarely needed).
    void Flush();

#pragma endregion

private:
    const LineDrawer* _drawer{};

    Transform _cameraViewTransform{};

    glm::mat4 _projectionMatrix{1.f};

    glm::vec3 _color{1.f};

    std::vector<glm::vec3> _vertices{};

    bool _flushed{false};
};

// Draws lines into the framebuffer that is bound.
class LineDrawer {
public:
    explicit LineDrawer(GpuDevice& device);

    LineDrawer(const LineDrawer&) = delete;

    LineDrawer& operator=(const LineDrawer&) = delete;

    LineDrawer(LineDrawer&&) = delete;

    LineDrawer& operator=(LineDrawer&&) = delete;

    // Start a batched draw, as seen with the given view and projection.
    [[nodiscard]] LineBatch BeginBatch(const Transform& viewTransform, const glm::mat4& projectionMatrix, glm::vec3 color = {0.f, 1.f, 0.f}) const;

    // Draws lines, two vertices each, that are already in the space of the view: what a batch does with its lines when it is flushed.
    void Draw(const glm::mat4& projectionMatrix, glm::vec3 color, std::span<const glm::vec3> viewSpaceVertices) const;

private:
    GpuDevice& _device;

    GpuPipeline _pipeline;

    // The vertices of the batch being drawn: it holds the largest so far, and a batch rewrites it.
    mutable GpuBuffer _vertexBuffer;
};