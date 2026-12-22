#pragma once

/**
 * \brief What the editor draws to debug. The user chooses it in the Debug menu.
 */
struct DebugDrawSettings {
    /**
     * \brief Whether the ray of every click in the viewport is drawn, for some seconds.
     */
    bool ShowPickingRay{false};
};
