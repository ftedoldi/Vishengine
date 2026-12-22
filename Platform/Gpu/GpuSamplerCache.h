#pragma once

#include "Platform/Gpu/GpuSampler.h"
#include "Platform/Gpu/VulkanHandles.h"

#include <utility>
#include <vector>

/**
 * \brief The samplers of a device: one for each description, kept for as long as the cache lives.
 */
class GpuSamplerCache {
public:
    /**
     * \brief Makes an empty cache.
     * \param device The Vulkan device. It outlives the cache.
     */
    explicit GpuSamplerCache(VkDevice device);

    /**
     * \brief Gives the sampler with some settings, the same one every time.
     * \param description How the sampler reads an image.
     * \return The sampler, valid while the cache lives.
     */
    [[nodiscard]] GpuSampler Get(const GpuSamplerDesc& description);

private:
    VkDevice _device{};

    std::vector<std::pair<GpuSamplerDesc, VE::Vulkan::Unique<VkSampler>>> _samplers{};
};
