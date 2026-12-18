#include "LineDrawer.h"

#include "Platform/GpuCommands.h"
#include "Platform/GpuDevice.h"
#include "Platform/Paths.h"
#include "Platform/RenderFormats.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

namespace {

// The block PushConstants of DebugLineConstants.glsl (std140).
struct DebugLineConstants {
    glm::mat4 Projection{};
    glm::vec3 DebugColor{};
};

static_assert(offsetof(DebugLineConstants, DebugColor) == 64);

void AppendCircle(const glm::vec3 center,
                  const float radius,
                  const glm::vec3 axis0,
                  const glm::vec3 axis1,
                  const int segments,
                  std::vector<glm::vec3>& out) {
    const float step{glm::two_pi<float>() / static_cast<float>(segments)};
    for (int i{0}; i < segments; ++i) {
        const float a0{step * static_cast<float>(i)};
        const float a1{step * static_cast<float>(i + 1)};

        out.push_back(center + radius * (glm::cos(a0) * axis0 + glm::sin(a0) * axis1));
        out.push_back(center + radius * (glm::cos(a1) * axis0 + glm::sin(a1) * axis1));
    }
}

void AppendBoxEdges(const glm::vec3 min,
                    const glm::vec3 max,
                    std::vector<glm::vec3>& out) {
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

} // namespace

LineBatch::~LineBatch() {
    if (!_flushed) {
        Flush();
    }
}

LineBatch::LineBatch(LineBatch&& other) noexcept
    : _owner{other._owner},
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

void LineBatch::AddSphere(const glm::vec3 centerWorld,
                                  const float radius,
                                  const uint32_t segments) {
    const glm::vec3 centerView{_cameraViewTransform.TransformPosition(centerWorld)};
    const int seg{static_cast<int>(segments)};

    _vertices.reserve(_vertices.size() + static_cast<size_t>(segments) * 6);

    AppendCircle(centerView, radius, {1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, seg, _vertices);
    AppendCircle(centerView, radius, {1.f, 0.f, 0.f}, {0.f, 0.f, 1.f}, seg, _vertices);
    AppendCircle(centerView, radius, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}, seg, _vertices);
}

void LineBatch::AddBox(const glm::vec3 minWorld, const glm::vec3 maxWorld) {
    const size_t startIndex{_vertices.size()};
    AppendBoxEdges(minWorld, maxWorld, _vertices);

    // Transform the 24 vertices we just appended into view space.
    for (auto i{startIndex}; i < _vertices.size(); ++i) {
        _vertices[i] = _cameraViewTransform.TransformPosition(_vertices[i]);
    }
}

void LineBatch::Flush() {
    if (_flushed) {
        return;
    }

    _flushed = true;

    if (!_vertices.empty()) {
        _owner->_submit(_projectionMatrix, _color, _vertices);
    }
    _vertices.clear();
}

#pragma endregion

LineBatch::LineBatch(const LineDrawer* owner,
                         const Transform& cameraViewTransform,
                         const glm::mat4& projectionMatrix,
                         const glm::vec3 color)
    : _owner{owner}, _cameraViewTransform{cameraViewTransform}, _projectionMatrix{projectionMatrix}, _color{color} {
    // Reasonable default reservation; AddBox/AddSphere will grow as needed.
    _vertices.reserve(256);
}

LineDrawer::LineDrawer(GpuDevice& device)
    : _device{device},
      _pipeline{GpuPipeline::Graphics(device, Paths::GetSpirvDirectory() / "debug_vertex.spv", Paths::GetSpirvDirectory() / "debug_fragment.spv",
                                      {.VertexLayout = GpuVertexLayout::Positions,
                                       .Topology = GpuTopology::Lines,
                                       .ColorFormats = {VE::RenderFormats::Color},
                                       .DepthFormat = VE::RenderFormats::Depth})},
      _vertexBuffer{device, GpuBufferUsage::Vertex} {}

LineBatch LineDrawer::BeginBatch(const Transform& viewTransform, const glm::mat4& projectionMatrix, const glm::vec3 color) const {
    return LineBatch{this, viewTransform, projectionMatrix, color};
}

void LineDrawer::_submit(const glm::mat4& projectionMatrix,
                         const glm::vec3 color,
                         const std::span<const glm::vec3> viewSpaceVertices) const {
    auto& commands{_device.GetCommands()};
    commands.Use(_pipeline);
    commands.SetPushConstants(DebugLineConstants{.Projection = projectionMatrix, .DebugColor = color});

    // The largest batch so far fits: the next ones overwrite it, after the draws that read it.
    if (_vertexBuffer.GetBytes() < viewSpaceVertices.size_bytes()) {
        _vertexBuffer.Reallocate(std::max(viewSpaceVertices.size_bytes(), _vertexBuffer.GetBytes() * 2));
    }
    _vertexBuffer.Update(0, viewSpaceVertices);
    commands.BindVertexBuffer(0, _vertexBuffer);
    commands.Draw(static_cast<uint32_t>(viewSpaceVertices.size()));
}
