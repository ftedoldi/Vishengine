#pragma once

#include "Platform/Gpu/GpuSampler.h"
#include "Platform/Gpu/VulkanHandles.h"

#include <utility>
#include <vector>

/// @brief The samplers of a device: one for each description, kept for as long as it lives.
class GpuSamplerCache {
public:
    explicit GpuSamplerCache(VkDevice device);

    /// @brief The sampler with these settings, made the first time it is asked for.
    [[nodiscard]] GpuSampler Get(const GpuSamplerDesc& description);

private:
    VkDevice _device{};

    std::vector<std::pair<GpuSamplerDesc, VE::Vulkan::Unique<VkSampler>>> _samplers{};
};
