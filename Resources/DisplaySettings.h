#pragma once

/**
 * \brief How the frames reach the display. It is read at the end of every frame.
 */
struct DisplaySettings {
    /**
     * \brief Whether each frame waits for the display: no more frames than it can show, and no tearing. The wait is
     *  then also in the measured times, in whatever first waits for the GPU.
     */
    bool VSync{true};
};
