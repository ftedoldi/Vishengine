#pragma once

#include <ankerl/unordered_dense.h>
#include <entt/entt.hpp>
#include <yyjson.h>

#include <cstdint>

/**
 * \brief Writes and reads the scene files. See Docs/Serialization.md.
 */
namespace VE::Serialization {

/**
 * \brief The number that each entity has in a scene file, by its identifier in the registry.
 */
using EntityNumbers = ankerl::unordered_dense::map<entt::entity, uint32_t>;

/**
 * \brief The entity of the registry that stands for each entity of a scene file, by its number there.
 */
using NumberedEntities = ankerl::unordered_dense::map<uint32_t, entt::entity>;

/**
 * \brief Writes the fields of a described object, by their names, but the ones that are only computed. A field that
 *  cannot be written is left out, and the log says which.
 * \param document The document that the values are made in.
 * \param object The object, of a type that is registered.
 * \param numbers The numbers of the entities that a field can refer to.
 * \return An object of JSON, which belongs to the document.
 */
[[nodiscard]] yyjson_mut_val* WriteFields(yyjson_mut_doc* document, const entt::meta_any& object, const EntityNumbers& numbers);

/**
 * \brief Changes the fields of a described object that JSON has a value for, and keeps them inside their limits. What
 *  has no field, or is not a value of its field, changes nothing, and the log says which.
 * \param json An object of JSON.
 * \param object The object, of a type that is registered.
 * \param entities The entities that a field can refer to.
 */
void ReadFields(yyjson_val* json, entt::meta_any& object, const NumberedEntities& entities);

}
