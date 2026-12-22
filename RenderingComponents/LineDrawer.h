#pragma once

#include "Coordinates/Transform.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuPipeline.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <span>
#include <vector>

class LineDrawer;

/// @brief Lines of one color, given in the world and drawn together when the batch dies. See LineDrawer::BeginBatch().
class LineBatch {
public:
    /// @param drawer Draws the lines, and outlives the batch.
    LineBatch(const LineDrawer& drawer, const Transform& cameraViewTransform, const glm::mat4& projectionMatrix, glm::vec3 color);

    ~LineBatch();

    /// @brief The batch moved from draws nothing more.
    LineBatch(LineBatch&& other) noexcept;

    LineBatch(const LineBatch&) = delete("its lines would be drawn twice");

    LineBatch& operator=(const LineBatch&) = delete("its lines would be drawn twice");

    LineBatch& operator=(LineBatch&&) = delete("it would drop the lines not drawn yet: make a new batch");

#pragma region Drawing

    void AddLine(glm::vec3 startWorld, glm::vec3 endWorld);

    /// @brief Three circles, each of as many lines as segments.
    void AddSphere(glm::vec3 centerWorld, float radius, uint32_t segments = 16);

    void AddBox(glm::vec3 minWorld, glm::vec3 maxWorld);

    /// @brief Draws the lines now. The batch draws nothing more.
    void Flush();

#pragma endregion

private:
    const LineDrawer* _drawer{};

    Transform _cameraViewTransform{};

    glm::mat4 _projectionMatrix{1.f};

    glm::vec3 _color{1.f};

    // The two ends of each line, in the space of the view.
    std::vector<glm::vec3> _vertices{};

    bool _flushed{false};
};

/// @brief Draws lines into the framebuffer that is bound.
class LineDrawer {
public:
    /// @param pipeline RenderShaders::Lines. It outlives the drawer.
    LineDrawer(GpuDevice& device, const GpuPipeline& pipeline);

    LineDrawer(const LineDrawer&) = delete("its batches refer to it");

    LineDrawer& operator=(const LineDrawer&) = delete("its batches refer to it");

    LineDrawer(LineDrawer&&) = delete("its batches refer to it");

    LineDrawer& operator=(LineDrawer&&) = delete("its batches refer to it");

    /// @brief A batch of lines, as seen with the given view and projection.
    [[nodiscard]] LineBatch BeginBatch(const Transform& viewTransform, const glm::mat4& projectionMatrix, glm::vec3 color = {0.f, 1.f, 0.f}) const;

    /// @brief Draws lines, two vertices each, that are already in the space of the view.
    void Draw(const glm::mat4& projectionMatrix, glm::vec3 color, std::span<const glm::vec3> viewSpaceVertices) const;

private:
    GpuDevice& _device;

    const GpuPipeline& _pipeline;

    // As large as the largest batch so far: each batch writes it again, after the draws that read it.
    mutable GpuBuffer _vertexBuffer;
};
