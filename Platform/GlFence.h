#pragma once

// An OpenGL fence: signalled when the GPU has done everything that was asked before it. Deleted with its owner.
class GlFence {
public:
    ~GlFence();

    GlFence(const GlFence&) = delete("a fence has one owner");

    GlFence& operator=(const GlFence&) = delete("a fence has one owner");

    GlFence(GlFence&& other) noexcept;

    // Deletes the fence it held.
    GlFence& operator=(GlFence&& other) noexcept;

    // A fence after everything that was asked of the GPU until now.
    [[nodiscard]] static GlFence Insert();

    // Asks without waiting. Also sends the GPU what was asked, or what nobody waits for might never be sent.
    [[nodiscard]] bool IsSignalled() const;

private:
    explicit GlFence(void* sync);

    // The GLsync of OpenGL, which is a pointer. Null once moved from.
    void* _sync{nullptr};
};
