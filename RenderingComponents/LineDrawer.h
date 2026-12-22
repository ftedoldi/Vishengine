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

/**
 * \brief Lines of one color, given in the world and drawn together, at the latest when the batch is destroyed.
 */
class LineBatch {
public:
    /**
     * \brief Makes a batch without lines, as LineDrawer::BeginBatch() does.
     * \param drawer Draws the lines. It outlives the batch.
     * \param cameraViewTransform From the world to the view.
     * \param projectionMatrix From the view to clip space.
     * \param color The color of the lines, from 0 to 1.
     */
    LineBatch(const LineDrawer& drawer, const Transform& cameraViewTransform, const glm::mat4& projectionMatrix, glm::vec3 color);

    ~LineBatch();

    LineBatch(LineBatch&& other) noexcept;

    LineBatch(const LineBatch&) = delete("its lines would be drawn twice");

    LineBatch& operator=(const LineBatch&) = delete("its lines would be drawn twice");

    LineBatch& operator=(LineBatch&&) = delete("it would drop the lines not drawn yet: make a new batch");

#pragma region Drawing

    /**
     * \brief Adds a line.
     * \param startWorld Where the line starts, in the world.
     * \param endWorld Where the line ends, in the world.
     */
    void AddLine(glm::vec3 startWorld, glm::vec3 endWorld);

    /**
     * \brief Adds a sphere, shown by three circles.
     * \param centerWorld The center of the sphere, in the world.
     * \param radius The radius of the sphere.
     * \param segments How many lines each circle is made of.
     */
    void AddSphere(glm::vec3 centerWorld, float radius, uint32_t segments = 16);

    /**
     * \brief Adds the edges of a box whose sides are along the axes of the world.
     * \param minWorld The corner with the smallest coordinates, in the world.
     * \param maxWorld The corner with the largest coordinates, in the world.
     */
    void AddBox(glm::vec3 minWorld, glm::vec3 maxWorld);

    /**
     * \brief Draws the lines now. The batch draws nothing more, not even lines that are added later.
     */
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

/**
 * \brief Draws lines into the framebuffer that is bound.
 */
class LineDrawer {
public:
    /**
     * \brief Makes the drawer.
     * \param device The GPU device. It outlives the drawer.
     * \param pipeline The pipeline to draw with: RenderShaders::Lines. It outlives the drawer.
     */
    LineDrawer(GpuDevice& device, const GpuPipeline& pipeline);

    LineDrawer(const LineDrawer&) = delete("its batches refer to it");

    LineDrawer& operator=(const LineDrawer&) = delete("its batches refer to it");

    LineDrawer(LineDrawer&&) = delete("its batches refer to it");

    LineDrawer& operator=(LineDrawer&&) = delete("its batches refer to it");

    /**
     * \brief Makes a batch of lines, seen from a viewpoint.
     * \param viewTransform From the world to the view.
     * \param projectionMatrix From the view to clip space.
     * \param color The color of the lines, from 0 to 1.
     * \return The batch, without lines. The drawer outlives it.
     */
    [[nodiscard]] LineBatch BeginBatch(const Transform& viewTransform, const glm::mat4& projectionMatrix, glm::vec3 color = {0.f, 1.f, 0.f}) const;

    /**
     * \brief Draws lines that are already in the space of the view.
     * \param projectionMatrix From the view to clip space.
     * \param color The color of the lines, from 0 to 1.
     * \param viewSpaceVertices The two ends of each line, a line after the other.
     */
    void Draw(const glm::mat4& projectionMatrix, glm::vec3 color, std::span<const glm::vec3> viewSpaceVertices) const;

private:
    GpuDevice& _device;

    const GpuPipeline& _pipeline;

    // As large as the largest batch so far: each batch writes it again, after the draws that read it.
    mutable GpuBuffer _vertexBuffer;
};
