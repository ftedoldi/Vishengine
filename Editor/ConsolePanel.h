#pragma once

#include "IPanel.h"

#include <cstdint>

/**
 * @brief Shows the engine log (see Core/Log.h): severity filters, text search, auto-scroll and copy to clipboard.
 */
class ConsolePanel final : public IPanel {
public:
    ConsolePanel() = default;

    void OnRender(entt::dispatcher& dispatcher, entt::registry& registry) override;

private:
    void _drawToolbar(uint32_t infoCount, uint32_t warningCount, uint32_t errorCount);

    bool _showInfo{true};
    bool _showWarnings{true};
    bool _showErrors{true};

    char _filter[128]{};

    uint64_t _lastSeenRevision{};
};
