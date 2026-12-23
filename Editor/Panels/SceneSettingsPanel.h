#pragma once

#include "Editor/Panels/IPanel.h"

/**
 * \brief Shows what is decided for the whole scene, as the gravity, and is saved with it: the resources that the engine
 *  and the game have registered.
 */
class SceneSettingsPanel : public IPanel {
public:
    void OnRender(entt::dispatcher& dispatcher, entt::registry& registry) override;
};
