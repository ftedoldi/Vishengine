#pragma once

#include "IPanel.h"

#include <array>
#include <cstdint>

/**
 * \brief Shows the log of the engine. The messages can be chosen by how serious they are and by their text, and
 *  copied.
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

    std::array<char, 128> _filter{};

    uint64_t _lastSeenRevision{};
};
