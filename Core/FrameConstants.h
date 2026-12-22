#pragma once

#include <cstdint>

/**
 * \brief The limits of the FrameClock.
 */
namespace VE::Frame {

/**
 * \brief How long a frame counts at the most, in seconds. One that lasts more, e.g. after a breakpoint or while a
 *  window is dragged, counts as this long.
 */
constexpr double MaxDeltaSeconds{0.25};

/**
 * \brief How many steps the simulation makes in a frame at the most. The time beyond them is dropped: when it cannot
 *  keep up, the simulation slows down.
 */
constexpr uint32_t MaxStepsPerFrame{8};

}
