#pragma once

/**
 * \brief Marks an entity whose rope, cloth or loose particles are an effect, only to be seen: the colliders push it, it
 *  pushes nothing, and the game cannot read where it is. For many particles, as debris or sand. See Docs/Physics.md.
 */
struct PhysicsEffectTag {

};
