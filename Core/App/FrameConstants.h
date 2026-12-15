#pragma once

#include <cstdint>

// Of the FrameClock, shared by it and the tests.
namespace VE::Frame {

// A longer frame, e.g. after a breakpoint or while a window is dragged, counts as this long.
constexpr double MaxDeltaSeconds{0.25};

// If the simulation cannot keep up, the time beyond these steps is dropped: it slows down, instead of asking for more and more
// steps in every frame, each making the frame longer (the "spiral of death").
constexpr uint32_t MaxStepsPerFrame{8};

}
