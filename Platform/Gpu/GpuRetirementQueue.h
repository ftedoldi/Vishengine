#pragma once

#include <cstdint>
#include <functional>
#include <vector>

/**
 * \brief What waits to be destroyed until the GPU is done with the commands that may use it.
 */
class GpuRetirementQueue {
public:
    /**
     * \brief Makes something wait to be destroyed.
     * \param serial The serial of the last commands that may use it, not less than the ones given before.
     * \param destroy Destroys it. It is called once, when what is done is collected.
     */
    void Add(uint64_t serial, std::move_only_function<void()> destroy);

    /**
     * \brief Destroys what waited for commands that are done.
     * \param completedSerial The last serial whose commands are done.
     */
    void Collect(uint64_t completedSerial);

private:
    struct Retired {
        uint64_t Serial{};
        std::move_only_function<void()> Destroy{};
    };

    // In the order of their serials.
    std::vector<Retired> _retired{};
};
