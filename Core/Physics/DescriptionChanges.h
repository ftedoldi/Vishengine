#pragma once

#include <entt/entt.hpp>

#include <vector>

/**
 * \brief Remembers the entities whose rope, cloth or loose particles were replaced or removed, or became an effect, or
 *  are no longer one: their particles are not what the description says.
 */
class DescriptionChanges {
public:
    /**
     * \brief Begins to follow the descriptions.
     * \param registry The registry of the scene. It outlives this.
     */
    explicit DescriptionChanges(entt::registry& registry);

    ~DescriptionChanges();

    DescriptionChanges(const DescriptionChanges&) = delete("connected to the signals of the registry by its address");

    DescriptionChanges& operator=(const DescriptionChanges&) = delete("connected to the signals of the registry by its address");

    DescriptionChanges(DescriptionChanges&&) = delete("connected to the signals of the registry by its address");

    DescriptionChanges& operator=(DescriptionChanges&&) = delete("connected to the signals of the registry by its address");

    /**
     * \brief Gives the entities that changed since the last call, and forgets them.
     * \return The entities. Some may be there more than once, and some may be gone.
     */
    [[nodiscard]] std::vector<entt::entity> Take();

private:
    void _onChanged(entt::registry& registry, entt::entity entity);

    entt::registry& _registry;

    std::vector<entt::entity> _entities{};
};
