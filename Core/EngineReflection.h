#pragma once

namespace VE::Reflection {

/**
 * @brief Registers the components of the engine that are described with entt::meta, so that the editor can show them.
 *
 * Called once more, it changes nothing. See Docs/Reflection.md.
 */
void RegisterEngineComponents();

}
