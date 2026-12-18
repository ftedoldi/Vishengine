#include "GpuCommands.h"

#include "Platform/GpuBuffer.h"
#include "Platform/GpuDevice.h"
#include "Platform/GpuPipeline.h"
#include "Platform/VulkanCheck.h"
#include "Shaders/GlslShaders/Bindings.h"

#include <vulkan/vulkan.h>

#include <vk_mem_alloc.h>

#include <algorithm>
#include <bit>
#include <cassert>
#include <cstring>

namespace {

using VE::Vulkan::Check;

// What vkCmdUpdateBuffer takes inside the command buffer: more goes through the staging memory.
constexpr std::size_t MaxInlineUpdateBytes{8192};

constexpr std::size_t StagingChunkBytes{16u << 20};

// A buffer is bound for the dummy, for what has nothing bound: it must be as large as any block of a shader.
constexpr std::size_t DummyBytes{4096};

constexpr VkShaderStageFlags AllShaderStages{VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT};

// Where a barrier of the buffers goes: everything that reads or writes a buffer. What is written by a copy or a shader is read by all.
constexpr VkPipelineStageFlags2 BufferStages{VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_TRANSFER_BIT | VK_PIPELINE_STAGE_2_VERTEX_INPUT_BIT |
                                              VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT |
                                              VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT};

constexpr VkAccessFlags2 BufferReads{VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_UNIFORM_READ_BIT | VK_ACCESS_2_TRANSFER_READ_BIT |
                                      VK_ACCESS_2_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_2_INDEX_READ_BIT | VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT};

constexpr VkAccessFlags2 BufferWrites{VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT};

// What is on the left of a bit that VkWriteDescriptorSet needs: the type of a binding.
VkDescriptorType TypeOfBinding(const uint32_t binding) {
    if (binding >= VE::Bindings::TextureDiffuseBinding) {
        return VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    }
    return binding >= VE::Bindings::StepBinding ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
}

// The index of a bind point in the arrays that have one value for graphics and one for compute.
std::size_t BindPointIndex(const VkPipelineBindPoint bindPoint) {
    return bindPoint == VK_PIPELINE_BIND_POINT_COMPUTE ? 1 : 0;
}

std::size_t AlignUp(const std::size_t value, const std::size_t alignment) {
    return (value + alignment - 1) / alignment * alignment;
}

}

GpuCommands::GpuCommands(GpuDevice& device) : _device{device} {
    const VkBufferCreateInfo bufferInfo{
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = DummyBytes,
        .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };
    const VmaAllocationCreateInfo allocationInfo{.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
    Check(vmaCreateBuffer(_device.GetAllocator(), &bufferInfo, &allocationInfo, &_dummyBuffer, &_dummyAllocation, nullptr), "vmaCreateBuffer");
    for (uint32_t binding{0}; binding < BindingCount; ++binding) {
        _bindings[binding].Buffer = _dummyBuffer;
    }
}

GpuCommands::~GpuCommands() {
    // The device waited for the GPU.
    for (const auto& chunk : _chunks) {
        vmaDestroyBuffer(_device.GetAllocator(), chunk.Buffer, chunk.Allocation);
    }
    if (_readbackBuffer != VK_NULL_HANDLE) {
        vmaDestroyBuffer(_device.GetAllocator(), _readbackBuffer, _readbackAllocation);
    }
    vmaDestroyBuffer(_device.GetAllocator(), _dummyBuffer, _dummyAllocation);
}

#pragma region Buffers

void GpuCommands::Update(const GpuBuffer& buffer, const std::size_t offset, const std::span<const std::byte> bytes) {
    assert(buffer.HasStorage() && offset + bytes.size() <= buffer.GetBytes());
    if (bytes.empty()) {
        return;
    }
    const VkCommandBuffer commandBuffer{GetCommandBuffer()};
    _beforeAccess(true);
    if (bytes.size() <= MaxInlineUpdateBytes && offset % 4 == 0 && bytes.size() % 4 == 0) {
        vkCmdUpdateBuffer(commandBuffer, buffer.GetHandle(), offset, bytes.size(), bytes.data());
    } else {
        const StagingSpace staging{_allocateStaging(bytes.size())};
        std::memcpy(staging.Mapped, bytes.data(), bytes.size());
        const VkBufferCopy region{.srcOffset = staging.Offset, .dstOffset = offset, .size = bytes.size()};
        vkCmdCopyBuffer(commandBuffer, staging.Buffer, buffer.GetHandle(), 1, &region);
    }
    _hasPendingWrites = true;
}

void GpuCommands::Copy(const GpuBuffer& source, const std::size_t sourceOffset, const GpuBuffer& destination, const std::size_t destinationOffset,
                       const std::size_t bytes) {
    assert(source.HasStorage() && destination.HasStorage());
    assert(sourceOffset + bytes <= source.GetBytes() && destinationOffset + bytes <= destination.GetBytes());
    if (bytes == 0) {
        return;
    }
    const VkCommandBuffer commandBuffer{GetCommandBuffer()};
    _beforeAccess(true);
    const VkBufferCopy region{.srcOffset = sourceOffset, .dstOffset = destinationOffset, .size = bytes};
    vkCmdCopyBuffer(commandBuffer, source.GetHandle(), destination.GetHandle(), 1, &region);
    _hasPendingWrites = true;
}

void GpuCommands::Clear(const GpuBuffer& buffer, const std::size_t offset, const std::size_t bytes, const std::span<const uint32_t> pattern) {
    assert(buffer.HasStorage() && offset + bytes <= buffer.GetBytes() && !pattern.empty());
    assert(offset % 4 == 0 && bytes % (pattern.size() * 4) == 0);
    if (bytes == 0) {
        return;
    }
    if (pattern.size() > 1) {
        // vkCmdFillBuffer repeats one word: a pattern of more is sent.
        std::vector<uint32_t> words(bytes / 4);
        for (auto word{0uz}; word < words.size(); ++word) {
            words[word] = pattern[word % pattern.size()];
        }
        Update(buffer, offset, std::as_bytes(std::span{words}));
        return;
    }
    const VkCommandBuffer commandBuffer{GetCommandBuffer()};
    _beforeAccess(true);
    vkCmdFillBuffer(commandBuffer, buffer.GetHandle(), offset, bytes, pattern.front());
    _hasPendingWrites = true;
}

void GpuCommands::Read(const GpuBuffer& buffer, const std::size_t offset, const std::span<std::byte> bytes) {
    assert(buffer.HasStorage() && offset + bytes.size() <= buffer.GetBytes());
    if (bytes.empty()) {
        return;
    }
    if (_readbackBytes < bytes.size()) {
        // The one that was too small is not in use: the last read waited.
        if (_readbackBuffer != VK_NULL_HANDLE) {
            vmaDestroyBuffer(_device.GetAllocator(), _readbackBuffer, _readbackAllocation);
        }
        const VkBufferCreateInfo bufferInfo{
            .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
            .size = bytes.size(),
            .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        };
        // Memory that the CPU reads with no order: it is read back, so it is the kind that is cached.
        const VmaAllocationCreateInfo allocationInfo{
            .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
            .usage = VMA_MEMORY_USAGE_AUTO,
        };
        VmaAllocationInfo allocation{};
        Check(vmaCreateBuffer(_device.GetAllocator(), &bufferInfo, &allocationInfo, &_readbackBuffer, &_readbackAllocation, &allocation), "vmaCreateBuffer");
        _readbackMapped = static_cast<std::byte*>(allocation.pMappedData);
        _readbackBytes = bytes.size();
    }

    const VkCommandBuffer commandBuffer{GetCommandBuffer()};
    _beforeAccess(false);
    const VkBufferCopy region{.srcOffset = offset, .dstOffset = 0, .size = bytes.size()};
    vkCmdCopyBuffer(commandBuffer, buffer.GetHandle(), _readbackBuffer, 1, &region);
    // What the copy wrote is there for the CPU when the GPU is done.
    const VkMemoryBarrier2 barrier{
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
        .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT,
        .dstAccessMask = VK_ACCESS_2_HOST_READ_BIT,
    };
    const VkDependencyInfo dependency{.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &barrier};
    vkCmdPipelineBarrier2(commandBuffer, &dependency);

    _device.FlushAndWait();
    Check(vmaInvalidateAllocation(_device.GetAllocator(), _readbackAllocation, 0, bytes.size()), "vmaInvalidateAllocation");
    std::memcpy(bytes.data(), _readbackMapped, bytes.size());
}

#pragma endregion

#pragma region Resources of the shaders

void GpuCommands::BindStorageBuffer(const uint32_t binding, const GpuBuffer& buffer, const std::size_t offset, const std::size_t bytes) {
    assert(binding < VE::Bindings::StepBinding);
    _bindBuffer(binding, buffer, offset, bytes);
}

void GpuCommands::BindUniformBuffer(const uint32_t binding, const GpuBuffer& buffer, const std::size_t offset, const std::size_t bytes) {
    assert(binding >= VE::Bindings::StepBinding && binding < VE::Bindings::TextureDiffuseBinding);
    _bindBuffer(binding, buffer, offset, bytes);
}

#pragma endregion

#pragma region Pipelines

void GpuCommands::Use(const GpuPipeline& pipeline) {
    _pipelines[BindPointIndex(pipeline.GetBindPoint())] = pipeline.GetHandle();
}

void GpuCommands::Dispatch(const uint32_t groupCountX, const uint32_t groupCountY, const uint32_t groupCountZ) {
    assert(_pipelines[BindPointIndex(VK_PIPELINE_BIND_POINT_COMPUTE)] != VK_NULL_HANDLE);
    if (groupCountX == 0 || groupCountY == 0 || groupCountZ == 0) {
        return;
    }
    const VkCommandBuffer commandBuffer{GetCommandBuffer()};
    // A dispatch may read and write any buffer: it follows what was written, and what is written after it follows it.
    _beforeAccess(true);
    _prepareToRun(VK_PIPELINE_BIND_POINT_COMPUTE);
    vkCmdDispatch(commandBuffer, groupCountX, groupCountY, groupCountZ);
    _hasPendingWrites = true;
}

#pragma endregion

#pragma region For the device and the objects of the GPU

VkCommandBuffer GpuCommands::GetCommandBuffer() {
    if (_commandBuffer == VK_NULL_HANDLE) {
        _commandBuffer = _device._acquireCommandBuffer();
        const VkCommandBufferBeginInfo beginInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
        Check(vkBeginCommandBuffer(_commandBuffer, &beginInfo), "vkBeginCommandBuffer");
        // What a command buffer finds: no pipeline, no push constants and no descriptors. They are given when they are needed.
        _boundPipelines.fill(VK_NULL_HANDLE);
        _arePushConstantsPushed = false;
        _dirtyBindings.fill((1u << BindingCount) - 1);
        _hasPendingWrites = false;
        _hasPendingReads = false;
        if (!_isDummyCleared) {
            vkCmdFillBuffer(_commandBuffer, _dummyBuffer, 0, VK_WHOLE_SIZE, 0);
            _isDummyCleared = true;
            _hasPendingWrites = true;
        }
    }
    return _commandBuffer;
}

VkCommandBuffer GpuCommands::End() {
    const VkCommandBuffer commandBuffer{_commandBuffer};
    if (commandBuffer != VK_NULL_HANDLE) {
        Check(vkEndCommandBuffer(commandBuffer), "vkEndCommandBuffer");
        _commandBuffer = VK_NULL_HANDLE;
    }
    return commandBuffer;
}

void GpuCommands::OnSubmitted(const uint64_t serial) {
    for (const auto chunk : _usedChunks) {
        _chunks[chunk].Serial = serial;
    }
    _usedChunks.clear();
}

void GpuCommands::ReplaceBuffer(const VkBuffer oldBuffer, const VkBuffer newBuffer) {
    for (uint32_t binding{0}; binding < BindingCount; ++binding) {
        if (_bindings[binding].Buffer == oldBuffer) {
            _bindings[binding].Buffer = newBuffer != VK_NULL_HANDLE ? newBuffer : _dummyBuffer;
            for (auto& dirty : _dirtyBindings) {
                dirty |= 1u << binding;
            }
        }
    }
}

#pragma endregion

void GpuCommands::_bindBuffer(const uint32_t binding, const GpuBuffer& buffer, const std::size_t offset, const std::size_t bytes) {
    _bindings[binding] = {
        .Buffer = buffer.HasStorage() ? buffer.GetHandle() : _dummyBuffer,
        .Offset = offset,
        .Range = bytes == WholeBuffer ? VK_WHOLE_SIZE : bytes,
    };
    for (auto& dirty : _dirtyBindings) {
        dirty |= 1u << binding;
    }
}

void GpuCommands::_beforeAccess(const bool writes) {
    if (!_hasPendingWrites && !(writes && _hasPendingReads)) {
        return;
    }
    VkPipelineStageFlags2 sourceStages{0};
    VkAccessFlags2 sourceAccesses{0};
    if (_hasPendingWrites) {
        sourceStages |= VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        sourceAccesses |= BufferWrites;
    }
    if (_hasPendingReads) {
        sourceStages |= VK_PIPELINE_STAGE_2_VERTEX_INPUT_BIT | VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT |
                        VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT;
        sourceAccesses |= BufferReads & ~VK_ACCESS_2_TRANSFER_READ_BIT;
    }
    const VkMemoryBarrier2 barrier{
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = sourceStages,
        .srcAccessMask = sourceAccesses,
        .dstStageMask = BufferStages,
        .dstAccessMask = BufferReads | BufferWrites,
    };
    const VkDependencyInfo dependency{.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &barrier};
    vkCmdPipelineBarrier2(_commandBuffer, &dependency);
    _hasPendingWrites = false;
    _hasPendingReads = false;
}

void GpuCommands::_prepareToRun(const VkPipelineBindPoint bindPoint) {
    const std::size_t index{BindPointIndex(bindPoint)};
    if (_boundPipelines[index] != _pipelines[index]) {
        vkCmdBindPipeline(_commandBuffer, bindPoint, _pipelines[index]);
        _boundPipelines[index] = _pipelines[index];
    }
    if (!_arePushConstantsPushed && _pushConstantBytes > 0) {
        vkCmdPushConstants(_commandBuffer, _device.GetPipelineLayout(), AllShaderStages, 0, static_cast<uint32_t>(_pushConstantBytes), _pushConstants.data());
        _arePushConstantsPushed = true;
    }
    _pushDescriptors(bindPoint);
}

void GpuCommands::_pushDescriptors(const VkPipelineBindPoint bindPoint) {
    uint32_t& dirty{_dirtyBindings[BindPointIndex(bindPoint)]};
    if (dirty == 0) {
        return;
    }
    std::array<VkDescriptorBufferInfo, BindingCount> bufferInfos{};
    std::array<VkWriteDescriptorSet, BindingCount> writes{};
    uint32_t count{0};
    for (uint32_t binding{0}; binding < VE::Bindings::TextureDiffuseBinding; ++binding) {
        if ((dirty & (1u << binding)) == 0) {
            continue;
        }
        const Binding& bound{_bindings[binding]};
        bufferInfos[count] = {.buffer = bound.Buffer, .offset = bound.Offset, .range = bound.Range};
        writes[count] = {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstBinding = binding,
            .descriptorCount = 1,
            .descriptorType = TypeOfBinding(binding),
            .pBufferInfo = &bufferInfos[count],
        };
        ++count;
    }
    if (count > 0) {
        _device.GetPushDescriptorFunction()(_commandBuffer, bindPoint, _device.GetPipelineLayout(), 0, count, writes.data());
    }
    // The textures are pushed when they are bound.
    dirty &= ~((1u << VE::Bindings::TextureDiffuseBinding) - 1);
}

GpuCommands::StagingSpace GpuCommands::_allocateStaging(const std::size_t bytes) {
    constexpr std::size_t alignment{256};
    // The chunk in use, if the bytes fit.
    if (!_usedChunks.empty()) {
        StagingChunk& chunk{_chunks[_usedChunks.back()]};
        const std::size_t offset{AlignUp(chunk.Used, alignment)};
        if (offset + bytes <= chunk.Size) {
            chunk.Used = offset + bytes;
            return {chunk.Buffer, offset, chunk.Mapped + offset};
        }
    }

    // Another that the GPU is done with, large enough.
    const uint64_t completed{_device.GetCompletedSerial()};
    std::size_t index{_chunks.size()};
    for (auto candidate{0uz}; candidate < _chunks.size(); ++candidate) {
        const bool isInUse{std::ranges::contains(_usedChunks, candidate)};
        if (!isInUse && _chunks[candidate].Serial <= completed && _chunks[candidate].Size >= bytes) {
            index = candidate;
            break;
        }
    }
    if (index == _chunks.size()) {
        const std::size_t size{std::max(StagingChunkBytes, AlignUp(bytes, alignment))};
        const VkBufferCreateInfo bufferInfo{
            .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
            .size = size,
            .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        };
        const VmaAllocationCreateInfo allocationInfo{
            .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
            .usage = VMA_MEMORY_USAGE_AUTO,
        };
        StagingChunk chunk{.Size = size};
        VmaAllocationInfo allocation{};
        Check(vmaCreateBuffer(_device.GetAllocator(), &bufferInfo, &allocationInfo, &chunk.Buffer, &chunk.Allocation, &allocation), "vmaCreateBuffer");
        chunk.Mapped = static_cast<std::byte*>(allocation.pMappedData);
        _chunks.push_back(chunk);
    }
    _chunks[index].Used = bytes;
    _chunks[index].Serial = 0;
    _usedChunks.push_back(index);
    return {_chunks[index].Buffer, 0, _chunks[index].Mapped};
}

void GpuCommands::_sendPushConstants(const std::span<const std::byte> bytes) {
    assert(bytes.size() % 4 == 0 && bytes.size() <= VE::PushConstants::MaxBytes);
    std::ranges::copy(bytes, _pushConstants.begin());
    _pushConstantBytes = bytes.size();
    _arePushConstantsPushed = false;
}
