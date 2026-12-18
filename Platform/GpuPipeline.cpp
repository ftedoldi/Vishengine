#include "GpuPipeline.h"

#include "Platform/GpuDevice.h"
#include "Platform/Paths.h"
#include "Platform/VulkanCheck.h"

#include <vulkan/vulkan.h>

#include <cstddef>
#include <cstdint>
#include <format>
#include <fstream>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

using VE::Vulkan::Check;

std::vector<uint32_t> ReadSpirv(const std::filesystem::path& path) {
    std::ifstream stream{path, std::ios::binary | std::ios::ate};
    if (!stream) {
        throw std::runtime_error(std::format("Cannot open the shader {}", Paths::ToUtf8(path)));
    }
    const auto bytes{static_cast<std::size_t>(stream.tellg())};
    if (bytes == 0 || bytes % sizeof(uint32_t) != 0) {
        throw std::runtime_error(std::format("{} is not SPIR-V: its size is not a number of 32-bit words", Paths::ToUtf8(path)));
    }
    std::vector<uint32_t> words(bytes / sizeof(uint32_t));
    stream.seekg(0);
    stream.read(reinterpret_cast<char*>(words.data()), static_cast<std::streamsize>(bytes));
    return words;
}

// A shader as the driver takes it. Only needed while the pipeline is made.
VkShaderModule CreateShaderModule(const VkDevice device, const std::filesystem::path& spirvFile) {
    const std::vector<uint32_t> code{ReadSpirv(spirvFile)};
    const VkShaderModuleCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = code.size() * sizeof(uint32_t),
        .pCode = code.data(),
    };
    VkShaderModule module{};
    Check(vkCreateShaderModule(device, &info, nullptr, &module), "vkCreateShaderModule");
    return module;
}

}

GpuPipeline::GpuPipeline(GpuDevice& device, const VkPipeline pipeline, const VkPipelineBindPoint bindPoint)
    : _device{&device}, _pipeline{pipeline}, _bindPoint{bindPoint} {}

GpuPipeline GpuPipeline::Compute(GpuDevice& device, const std::filesystem::path& spirvFile) {
    const VkShaderModule shader{CreateShaderModule(device.GetDevice(), spirvFile)};
    const VkComputePipelineCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = shader, .pName = "main"},
        .layout = device.GetPipelineLayout(),
    };
    VkPipeline pipeline{};
    const VkResult result{vkCreateComputePipelines(device.GetDevice(), VK_NULL_HANDLE, 1, &info, nullptr, &pipeline)};
    vkDestroyShaderModule(device.GetDevice(), shader, nullptr);
    Check(result, std::format("vkCreateComputePipelines for {}", Paths::ToUtf8(spirvFile)));
    return GpuPipeline{device, pipeline, VK_PIPELINE_BIND_POINT_COMPUTE};
}

GpuPipeline::~GpuPipeline() {
    _retire();
}

GpuPipeline::GpuPipeline(GpuPipeline&& other) noexcept
    : _device{std::exchange(other._device, nullptr)},
      _pipeline{std::exchange(other._pipeline, VK_NULL_HANDLE)},
      _bindPoint{other._bindPoint} {}

GpuPipeline& GpuPipeline::operator=(GpuPipeline&& other) noexcept {
    if (this != &other) {
        _retire();
        _device = std::exchange(other._device, nullptr);
        _pipeline = std::exchange(other._pipeline, VK_NULL_HANDLE);
        _bindPoint = other._bindPoint;
    }
    return *this;
}

#pragma region Getters

VkPipeline GpuPipeline::GetHandle() const {
    return _pipeline;
}

VkPipelineBindPoint GpuPipeline::GetBindPoint() const {
    return _bindPoint;
}

#pragma endregion

void GpuPipeline::_retire() {
    if (_pipeline != VK_NULL_HANDLE) {
        // Commands that were recorded may still use it.
        _device->Retire([device = _device->GetDevice(), pipeline = _pipeline] { vkDestroyPipeline(device, pipeline, nullptr); });
        _pipeline = VK_NULL_HANDLE;
    }
}
