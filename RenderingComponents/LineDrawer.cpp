#include "LineDrawer.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuPipeline.h"

#include <glm/gtc/constants.hpp>

#include <array>
#include <cstddef>
#include <utility>

namespace {

// The block PushConstants of LineVertex.glsl (std140).
struct LineConstants {
    glm::mat4 Projection{};
    glm::vec3 Color{};
};

static_assert(offsetof(LineConstants, Color) == 64);

void AppendCircle(const glm::vec3 center, const float radius, const glm::vec3 axis0, const glm::vec3 axis1, const uint32_t segments,
                  std::vector<glm::vec3>& out) {
    const float step{glm::two_pi<float>() / static_cast<float>(segments)};
    for (uint32_t i{0}; i < segments; ++i) {
        const float a0{step * static_cast<float>(i)};
        const float a1{step * static_cast<float>(i + 1)};

        out.push_back(center + radius * (glm::cos(a0) * axis0 + glm::sin(a0) * axis1));
        out.push_back(center + radius * (glm::cos(a1) * axis0 + glm::sin(a1) * axis1));
    }
}

void AppendBoxEdges(const glm::vec3 min, const glm::vec3 max, std::vector<glm::vec3>& out) {
    const std::array<glm::vec3, 8> corners{{
        {min.x, min.y, min.z}, {max.x, min.y, min.z},
        {max.x, max.y, min.z}, {min.x, max.y, min.z},
        {min.x, min.y, max.z}, {max.x, min.y, max.z},
        {max.x, max.y, max.z}, {min.x, max.y, max.z},
    }};

    // The two corners of each edge.
    constexpr std::array<std::array<std::size_t, 2>, 12> edges{{
        {0, 1}, {1, 2}, {2, 3}, {3, 0},   // bottom
        {4, 5}, {5, 6}, {6, 7}, {7, 4},   // top
        {0, 4}, {1, 5}, {2, 6}, {3, 7},   // verticals
    }};

    for (const auto& [first, second] : edges) {
        out.push_back(corners[first]);
        out.push_back(corners[second]);
    }
}

}

LineBatch::LineBatch(const LineDrawer& drawer, const Transform& cameraViewTransform, const glm::mat4& projectionMatrix, const glm::vec3 color)
    : _drawer{&drawer}, _cameraViewTransform{cameraViewTransform}, _projectionMatrix{projectionMatrix}, _color{color} {
    // About ten boxes: more are added all the same.
    _vertices.reserve(256);
}

LineBatch::~LineBatch() {
    if (!_flushed) {
        Flush();
    }
}

LineBatch::LineBatch(LineBatch&& other) noexcept
    : _drawer{other._drawer},
      _cameraViewTransform{other._cameraViewTransform},
      _projectionMatrix{other._projectionMatrix},
      _color{other._color},
      _vertices{std::move(other._vertices)},
      _flushed{std::exchange(other._flushed, true)} {}

#pragma region Drawing

void LineBatch::AddLine(const glm::vec3 startWorld, const glm::vec3 endWorld) {
    _vertices.push_back(_cameraViewTransform.TransformPosition(startWorld));
    _vertices.push_back(_cameraViewTransform.TransformPosition(endWorld));
}

void LineBatch::AddSphere(const glm::vec3 centerWorld, const float radius, const uint32_t segments) {
    const glm::vec3 centerView{_cameraViewTransform.TransformPosition(centerWorld)};
    AppendCircle(centerView, radius, {1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, segments, _vertices);
    AppendCircle(centerView, radius, {1.f, 0.f, 0.f}, {0.f, 0.f, 1.f}, segments, _vertices);
    AppendCircle(centerView, radius, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}, segments, _vertices);
}

void LineBatch::AddBox(const glm::vec3 minWorld, const glm::vec3 maxWorld) {
    const std::size_t firstVertex{_vertices.size()};
    AppendBoxEdges(minWorld, maxWorld, _vertices);
    for (glm::vec3& vertex : std::span{_vertices}.subspan(firstVertex)) {
        vertex = _cameraViewTransform.TransformPosition(vertex);
    }
}

void LineBatch::Flush() {
    if (_flushed) {
        return;
    }

    _flushed = true;

    if (!_vertices.empty()) {
        _drawer->Draw(_projectionMatrix, _color, _vertices);
    }
    _vertices.clear();
}

#pragma endregion

LineDrawer::LineDrawer(GpuDevice& device, const GpuPipeline& pipeline) : _device{device}, _pipeline{pipeline}, _vertexBuffer{device, GpuBufferUsage::Vertex} {}

LineBatch LineDrawer::BeginBatch(const Transform& viewTransform, const glm::mat4& projectionMatrix, const glm::vec3 color) const {
    return LineBatch{*this, viewTransform, projectionMatrix, color};
}

void LineDrawer::Draw(const glm::mat4& projectionMatrix, const glm::vec3 color, const std::span<const glm::vec3> viewSpaceVertices) const {
    auto& commands{_device.GetCommands()};
    commands.Use(_pipeline);
    commands.SetPushConstants(LineConstants{.Projection = projectionMatrix, .Color = color});
    _vertexBuffer.Reserve(viewSpaceVertices.size_bytes());
    _vertexBuffer.Update(0, viewSpaceVertices);
    commands.BindVertexBuffer(0, _vertexBuffer);
    commands.Draw(static_cast<uint32_t>(viewSpaceVertices.size()));
}
