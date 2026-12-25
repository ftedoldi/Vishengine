#include "SceneTargets.h"

SceneTargets::SceneTargets(GpuDevice& device) : _device{device} {}

SceneTarget& SceneTargets::Prepare(const Handle<Framebuffer> output, const Framebuffer& framebuffer) {
    auto& target{_targets.try_emplace(output, _device, framebuffer.GetSize(), framebuffer.GetClearColor()).first->second};
    target.Resize(framebuffer.GetSize());
    return target;
}

const SceneTarget* SceneTargets::Find(const Handle<Framebuffer> output) const {
    const auto found{_targets.find(output)};
    return found != _targets.end() ? &found->second : nullptr;
}
