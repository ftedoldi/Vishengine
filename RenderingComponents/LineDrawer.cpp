#include "LineDrawer.h"

#include "Platform/Paths.h"

#include <glm/gtc/constants.hpp>

#include <array>
#include <cstddef>
#include <utility>

namespace {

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

LineDrawer::Batch::~Batch() {
    if (!_flushed) {
        Flush();
    }
}

LineDrawer::Batch::Batch(Batch&& other) noexcept
    : _owner{other._owner},
      _cameraViewTransform{other._cameraViewTransform},
      _projectionMatrix{other._projectionMatrix},
      _color{other._color},
      _vertices{std::move(other._vertices)},
      _flushed{std::exchange(other._flushed, true)} {}

#pragma region Batch drawing

void LineDrawer::Batch::AddLine(const glm::vec3 startWorld, const glm::vec3 endWorld) {
    _vertices.push_back(_cameraViewTransform.TransformPosition(startWorld));
    _vertices.push_back(_cameraViewTransform.TransformPosition(endWorld));
}

void LineDrawer::Batch::AddSphere(const glm::vec3 centerWorld,
                                  const float radius,
                                  const uint32_t segments) {
    const glm::vec3 centerView{_cameraViewTransform.TransformPosition(centerWorld)};
    const int seg{static_cast<int>(segments)};

    _vertices.reserve(_vertices.size() + static_cast<size_t>(segments) * 6);

    AppendCircle(centerView, radius, {1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, seg, _vertices);
    AppendCircle(centerView, radius, {1.f, 0.f, 0.f}, {0.f, 0.f, 1.f}, seg, _vertices);
    AppendCircle(centerView, radius, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}, seg, _vertices);
}

void LineDrawer::Batch::AddBox(const glm::vec3 minWorld, const glm::vec3 maxWorld) {
    const size_t startIndex{_vertices.size()};
    AppendBoxEdges(minWorld, maxWorld, _vertices);

    // Transform the 24 vertices we just appended into view space.
    for (auto i{startIndex}; i < _vertices.size(); ++i) {
        _vertices[i] = _cameraViewTransform.TransformPosition(_vertices[i]);
    }
}

void LineDrawer::Batch::Flush() {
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

LineDrawer::Batch::Batch(const LineDrawer* owner,
                         const Transform& cameraViewTransform,
                         const glm::mat4& projectionMatrix,
                         const glm::vec3 color)
    : _owner{owner}, _cameraViewTransform{cameraViewTransform}, _projectionMatrix{projectionMatrix}, _color{color} {
    // Reasonable default reservation; AddBox/AddSphere will grow as needed.
    _vertices.reserve(256);
}

LineDrawer::LineDrawer()
    : _shader{Paths::GetShadersDirectory() / "debug_vertex.glsl", Paths::GetShadersDirectory() / "debug_fragment.glsl"} {
    glGenVertexArrays(1, &_vao);
    glGenBuffers(1, &_vbo);

    glBindVertexArray(_vao);
    glBindBuffer(GL_ARRAY_BUFFER, _vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), nullptr);
    glBindVertexArray(0);
}

LineDrawer::~LineDrawer() {
    glDeleteBuffers(1, &_vbo);
    glDeleteVertexArrays(1, &_vao);
}

LineDrawer::Batch LineDrawer::BeginBatch(const Transform& viewTransform, const glm::mat4& projectionMatrix, const glm::vec3 color) const {
    return Batch{this, viewTransform, projectionMatrix, color};
}

void LineDrawer::_submit(const glm::mat4& projectionMatrix,
                         const glm::vec3 color,
                         const std::span<const glm::vec3> viewSpaceVertices) const {

    _shader.UseProgram();
    _shader.SetUniformMat4("Projection", projectionMatrix);
    _shader.SetUniformVec3("DebugColor", color.r, color.g, color.b);

    glBindVertexArray(_vao);
    glBindBuffer(GL_ARRAY_BUFFER, _vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(viewSpaceVertices.size() * sizeof(glm::vec3)),
                 viewSpaceVertices.data(),
                 GL_DYNAMIC_DRAW);

    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(viewSpaceVertices.size()));
    glBindVertexArray(0);
}
