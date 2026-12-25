#pragma once

/**
 * \brief What the renderer leaves out of a view. It is read in every frame, and is not saved: the image is the same.
 */
struct CullingSettings {
    /**
     * \brief Whether what is hidden behind something else is left out. Only to compare: without it the same is seen, slower.
     */
    bool Occlusion{true};
};
