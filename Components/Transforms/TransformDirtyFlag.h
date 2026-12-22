#pragma once

/**
 * \brief Marks an entity whose world transform does not follow its relative one yet. It goes in the next update of the
 *  transforms.
 */
struct TransformDirtyFlag {
};