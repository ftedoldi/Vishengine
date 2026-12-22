#pragma once

#include "Platform/Gpu/GpuBoundBuffer.h"
#include "Platform/Gpu/GpuConstants.h"

#include <array>
#include <cstdint>

/**
 * \brief The buffers that the draws take the vertices and the indices from. What is bound stays bound, also in the
 *  next command buffer.
 */
class GpuVertexBindings {
public:
    /**
     * \brief Makes the bindings, with nothing bound.
     * \param placeholder What a draw finds where nothing is bound. It outlives the bindings.
     */
    explicit GpuVertexBindings(VkBuffer placeholder);

#pragma region Binding

    /**
     * \brief Binds the buffer that the draws take an attribute of the vertices from.
     * \param binding The number of the attribute, less than VE::Gpu::MaxVertexBuffers.
     * \param buffer The buffer to bind, from its offset on.
     */
    void BindVertices(uint32_t binding, const GpuBoundBuffer& buffer);

    /**
     * \brief Binds the buffer that the draws take the indices from.
     * \param buffer The buffer to bind, with indices of 32 bits.
     */
    void BindIndices(const GpuBoundBuffer& buffer);

    /**
     * \brief Binds another storage of a buffer wherever the buffer is bound.
     * \param bufferId The number that tells the buffer from every other.
     * \param storage The storage that the buffer has now.
     */
    void SetStorage(uint64_t bufferId, VkBuffer storage);

#pragma endregion

#pragma region Recording

    /**
     * \brief Takes note that the command buffer has none of them: another one was begun, or something else bound its
     *  own.
     */
    void Invalidate();

    /**
     * \brief Records what the next draw lacks.
     * \param commandBuffer The command buffer to record in.
     */
    void Push(VkCommandBuffer commandBuffer);

#pragma endregion

private:
    std::array<GpuBoundBuffer, VE::Gpu::MaxVertexBuffers> _vertices{};

    GpuBoundBuffer _indices{};

    bool _areVerticesPushed{false};

    bool _areIndicesPushed{false};
};
