#pragma once

#include "Editor/Panels/IPanel.h"

#include <array>
#include <cstddef>

/**
 * \brief Shows how long the last frames took, and the timings of the Profiler. Hidden until the user asks for it.
 */
class ProfilerPanel final : public IPanel {
public:
    ProfilerPanel();

    void OnRender(entt::dispatcher& dispatcher, entt::registry& registry) override;

private:
    static constexpr std::size_t HistorySize{240};

    std::array<float, HistorySize> _frameTimes{};

    std::size_t _frameTimeOffset{0};
};
