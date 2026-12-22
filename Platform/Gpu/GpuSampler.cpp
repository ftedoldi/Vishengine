#include "GpuSampler.h"

GpuSampler::GpuSampler(const VkSampler sampler) : _sampler{sampler} {}

VkSampler GpuSampler::GetHandle() const {
    return _sampler;
}
