#pragma once

#include "Shaders/PushConstants.h"

#include <vulkan/vulkan_core.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

struct VmaAllocation_T;

class GpuBuffer;
class GpuDevice;
class GpuPipeline;

// What is asked of the GPU, recorded in the command buffer of the device in the order it is asked: the buffers that are written and
// copied, the resources that the shaders find at their numbers (as glBindBufferBase), the pipeline in use, its push constants, and
// the dispatches. Nothing is sent until the device submits. OpenGL does all of this in the context, one call after the other.
// Barriers are made as they are needed: what was written is seen by what comes next, without the caller saying so. See "Phase 1" in
// Docs/Vulkan.md.
class GpuCommands {
public:
    explicit GpuCommands(GpuDevice& device);

    ~GpuCommands();

    GpuCommands(const GpuCommands&) = delete("owns the staging memory");

    GpuCommands& operator=(const GpuCommands&) = delete("owns the staging memory");

    GpuCommands(GpuCommands&&) = delete("the device refers to it");

    GpuCommands& operator=(GpuCommands&&) = delete("the device refers to it");

    static constexpr std::size_t WholeBuffer{std::numeric_limits<std::size_t>::max()};

#pragma region Buffers

    // Writes bytes in a buffer: glNamedBufferSubData.
    void Update(const GpuBuffer& buffer, std::size_t offset, std::span<const std::byte> bytes);

    // glCopyNamedBufferSubData.
    void Copy(const GpuBuffer& source, std::size_t sourceOffset, const GpuBuffer& destination, std::size_t destinationOffset, std::size_t bytes);

    // Fills bytes of a buffer from offset with the words of pattern, one after the other: glClearNamedBufferSubData.
    void Clear(const GpuBuffer& buffer, std::size_t offset, std::size_t bytes, std::span<const uint32_t> pattern);

    // Fills bytes with what the buffer holds from offset. Waits for the GPU, which does everything that was recorded.
    void Read(const GpuBuffer& buffer, std::size_t offset, std::span<std::byte> bytes);

#pragma endregion

#pragma region Resources of the shaders

    // The buffer, or a part of it, that the shaders find at a number of Bindings.h.
    void BindStorageBuffer(uint32_t binding, const GpuBuffer& buffer, std::size_t offset = 0, std::size_t bytes = WholeBuffer);

    void BindUniformBuffer(uint32_t binding, const GpuBuffer& buffer, std::size_t offset = 0, std::size_t bytes = WholeBuffer);

#pragma endregion

#pragma region Pipelines

    // The pipeline of the next dispatches or draws: glUseProgram.
    void Use(const GpuPipeline& pipeline);

    // The values of the block PushConstants of the pipeline in use.
    template<VE::PushConstants::Block Constants>
    void SetPushConstants(const Constants& constants);

    // Runs the compute pipeline in use on groups of its invocations: glDispatchCompute.
    void Dispatch(uint32_t groupCountX, uint32_t groupCountY = 1, uint32_t groupCountZ = 1);

#pragma endregion

#pragma region For the device and the objects of the GPU

    // The command buffer where this records, begun if it was not. For what records commands of its own.
    [[nodiscard]] VkCommandBuffer GetCommandBuffer();

    // Ends the command buffer and gives it, null if nothing was recorded. The device sends it.
    [[nodiscard]] VkCommandBuffer End();

    // The device sent what was recorded, with this serial.
    void OnSubmitted(uint64_t serial);

    // What was bound as oldBuffer is bound as newBuffer (null: as nothing).
    void ReplaceBuffer(VkBuffer oldBuffer, VkBuffer newBuffer);

#pragma endregion

private:
    // The kinds of binding: a buffer, or later an image with its sampler.
    struct Binding {
        VkBuffer Buffer{};
        VkDeviceSize Offset{};
        VkDeviceSize Range{VK_WHOLE_SIZE};
    };

    // Memory that the CPU writes and the GPU reads, where what is sent to the GPU waits for its commands.
    struct StagingChunk {
        VkBuffer Buffer{};
        VmaAllocation_T* Allocation{};
        std::byte* Mapped{};
        std::size_t Size{};
        std::size_t Used{};
        // The submission whose commands read it. 0 when it was not used.
        uint64_t Serial{};
    };

    struct StagingSpace {
        VkBuffer Buffer{};
        std::size_t Offset{};
        std::byte* Mapped{};
    };

    static constexpr uint32_t BindingCount{18};

    void _bindBuffer(uint32_t binding, const GpuBuffer& buffer, std::size_t offset, std::size_t bytes);

    // Before something that reads or writes buffers: a barrier if what came before wrote them, or read them and this writes.
    void _beforeAccess(bool writes);

    // Before a dispatch or a draw: the pipeline in use, its push constants and its resources are in the command buffer.
    void _prepareToRun(VkPipelineBindPoint bindPoint);

    void _pushDescriptors(VkPipelineBindPoint bindPoint);

    [[nodiscard]] StagingSpace _allocateStaging(std::size_t bytes);

    void _sendPushConstants(std::span<const std::byte> bytes);

    GpuDevice& _device;

    VkCommandBuffer _commandBuffer{};

    // What the shaders find at each number: they stay when a command buffer ends, as the bindings of OpenGL stay.
    std::array<Binding, BindingCount> _bindings{};

    // Which bindings the descriptors of a bind point lack, since they were pushed: graphics and compute have their own.
    std::array<uint32_t, 2> _dirtyBindings{};

    // The pipeline in use for graphics and for compute (the index is the bind point): it stays when a command buffer ends, as the program
    // of OpenGL stays, and is bound in the next one when it is needed.
    std::array<VkPipeline, 2> _pipelines{};

    // What was bound in the command buffer being recorded.
    std::array<VkPipeline, 2> _boundPipelines{};

    // The values of the push constants, which stay too, and whether the command buffer has them.
    std::array<std::byte, VE::PushConstants::MaxBytes> _pushConstants{};

    std::size_t _pushConstantBytes{0};

    bool _arePushConstantsPushed{false};

    // Something wrote buffers (a copy, an update, a dispatch) since the last barrier.
    bool _hasPendingWrites{false};

    // Something read buffers (a draw) since the last barrier.
    bool _hasPendingReads{false};

    // Zeros, for what is bound to nothing or to nothing yet.
    VkBuffer _dummyBuffer{};

    VmaAllocation_T* _dummyAllocation{};

    bool _isDummyCleared{false};

    std::vector<StagingChunk> _chunks{};

    // The chunks that the command buffer being recorded reads.
    std::vector<std::size_t> _usedChunks{};

    // Where Read() copies to, and the CPU reads from.
    VkBuffer _readbackBuffer{};

    VmaAllocation_T* _readbackAllocation{};

    std::byte* _readbackMapped{};

    std::size_t _readbackBytes{0};
};

template<VE::PushConstants::Block Constants>
void GpuCommands::SetPushConstants(const Constants& constants) {
    _sendPushConstants(std::as_bytes(std::span<const Constants>{&constants, 1}));
}
