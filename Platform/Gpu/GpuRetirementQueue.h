#pragma once

#include <cstdint>
#include <functional>
#include <vector>

/// @brief What waits to be destroyed until the GPU is done with the commands that may use it.
class GpuRetirementQueue {
public:
    /// @param serial The one of the last commands that may use it: not less than the ones that were given before.
    void Add(uint64_t serial, std::move_only_function<void()> destroy);

    /// @brief Destroys what waited for the commands up to a serial.
    void Collect(uint64_t completedSerial);

private:
    struct Retired {
        uint64_t Serial{};
        std::move_only_function<void()> Destroy{};
    };

    // In the order of their serials.
    std::vector<Retired> _retired{};
};
