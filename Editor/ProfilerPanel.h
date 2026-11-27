#pragma once

#include "IPanel.h"

// Shows the timings collected by the Profiler (PROFILE_SCOPE and GPU timers).
class ProfilerPanel final : public IPanel {
public:
    ProfilerPanel();

    void OnRender(entt::dispatcher& dispatcher, entt::registry& registry) override;
};
