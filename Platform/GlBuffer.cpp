#include "GlBuffer.h"

#include <glad/gl.h>

#include <utility>

GlBuffer::GlBuffer(const uint32_t id) : _id{id} {}

GlBuffer::~GlBuffer() {
    if (_id != 0) {
        glDeleteBuffers(1, &_id);
    }
}

GlBuffer::GlBuffer(GlBuffer&& other) noexcept : _id{std::exchange(other._id, 0)} {}

GlBuffer& GlBuffer::operator=(GlBuffer&& other) noexcept {
    if (this != &other) {
        if (_id != 0) {
            glDeleteBuffers(1, &_id);
        }
        _id = std::exchange(other._id, 0);
    }
    return *this;
}

GlBuffer GlBuffer::Create() {
    uint32_t id{};
    glCreateBuffers(1, &id);
    return GlBuffer{id};
}

uint32_t GlBuffer::GetId() const {
    return _id;
}
