#include "GpuTimer.h"

#include <glad/gl.h>

GpuTimer::GpuTimer() {
    glCreateQueries(GL_TIME_ELAPSED, static_cast<GLsizei>(QueryCount), _queries.data());
}

GpuTimer::~GpuTimer() {
    glDeleteQueries(static_cast<GLsizei>(QueryCount), _queries.data());
}

#pragma region Measurement

void GpuTimer::Begin() {
    _collectAvailableResults();

    // Every query is still in flight: drop the oldest result rather than waiting for it.
    if (_issuedCount - _collectedCount == QueryCount) {
        ++_collectedCount;
    }

    glBeginQuery(GL_TIME_ELAPSED, _queries[_issuedCount % QueryCount]);
}

void GpuTimer::End() {
    glEndQuery(GL_TIME_ELAPSED);
    ++_issuedCount;
}

#pragma endregion

std::optional<float> GpuTimer::GetLatestMilliseconds() const {
    return _latestMilliseconds;
}

void GpuTimer::_collectAvailableResults() {
    // Queries complete in order, so stop at the first one that is not ready yet.
    while (_collectedCount < _issuedCount) {
        const auto query{_queries[_collectedCount % QueryCount]};

        GLint isAvailable{GL_FALSE};
        glGetQueryObjectiv(query, GL_QUERY_RESULT_AVAILABLE, &isAvailable);
        if (isAvailable == GL_FALSE) {
            return;
        }

        GLuint64 elapsedNanoseconds{};
        glGetQueryObjectui64v(query, GL_QUERY_RESULT, &elapsedNanoseconds);
        _latestMilliseconds = static_cast<float>(static_cast<double>(elapsedNanoseconds) / 1'000'000.0);
        ++_collectedCount;
    }
}
