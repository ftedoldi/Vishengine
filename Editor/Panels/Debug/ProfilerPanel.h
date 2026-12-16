#pragma once

#include "Editor/Panels/IPanel.h"

#include <array>
#include <cstddef>

// Shows the frame time history and the timings collected by the Profiler (PROFILE_SCOPE and GPU timers).
class ProfilerPanel final : public IPanel {
public:
    ProfilerPanel();

    void OnRender(entt::dispatcher& dispatcher, entt::registry& registry) override;

private:
    static constexpr std::size_t HistorySize{240};

    std::array<float, HistorySize> _frameTimes{};

    std::size_t _frameTimeOffset{0};
};
