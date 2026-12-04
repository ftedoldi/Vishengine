#pragma once

// How the frames reach the display. Read by the engine at the end of every frame, written by whoever lets the user choose, e.g. the
// profiler of the editor.
struct DisplaySettings {
    // Waits for the display before showing each frame: no more frames than it can show, and no tearing. The wait is not always in
    // the swap of the buffers: the driver may put it in the first call of the next frame that waits for the GPU (e.g. reading a buffer
    // back), so that whoever makes that call seems to cost a whole frame. Measured on 2026-12-04: the physics, which then read its
    // particles back for the debug lines, took 0.1 ms without it, and 9 ms with it. Without it the times of the profiler are the
    // real ones.
    bool VSync{true};
};
