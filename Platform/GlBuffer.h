#pragma once

#include <cstdint>

// An OpenGL buffer, deleted with its owner. One made by default holds none (0): Create() makes one.
class GlBuffer {
public:
    GlBuffer() = default;

    ~GlBuffer();

    GlBuffer(const GlBuffer&) = delete("a buffer has one owner");

    GlBuffer& operator=(const GlBuffer&) = delete("a buffer has one owner");

    GlBuffer(GlBuffer&& other) noexcept;

    // Deletes the buffer it held.
    GlBuffer& operator=(GlBuffer&& other) noexcept;

    // A new buffer, without storage.
    [[nodiscard]] static GlBuffer Create();

    // Its OpenGL name. 0 when it holds none.
    [[nodiscard]] uint32_t GetId() const;

private:
    explicit GlBuffer(uint32_t id);

    uint32_t _id{0};
};
