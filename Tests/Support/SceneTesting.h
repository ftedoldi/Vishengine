#pragma once

#include "Camera/CameraFactory.h"
#include "Editor/EditorCameraFactory.h"
#include "Components/BoundingBox.h"
#include "Components/Camera/ActiveCameraTag.h"
#include "Components/MeshNode.h"
#include "Components/Relationship.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"

#include <entt/entt.hpp>

/**
 * \brief Makes small scenes for the tests.
 */
namespace SceneTesting {

#pragma region Nodes

/**
 * \brief Makes a node without meshes, as the import of a model does. Its world transform is not up to date yet.
 * \param registry The registry of the scene.
 * \param relativeTransform The transform of the node, relative to its parent.
 * \param parent The parent of the node, null for none.
 * \return The node.
 */
entt::entity MakeNode(entt::registry& registry, const Transform& relativeTransform = Transform{},
                      entt::entity parent = entt::null);

/**
 * \brief Makes a node that has a box around it.
 * \param registry The registry of the scene.
 * \param position Where the node is, relative to its parent.
 * \param halfWidth Half of the side of the box.
 * \param parent The parent of the node, null for none.
 * \return The node.
 */
entt::entity MakeBoxNode(entt::registry& registry, glm::vec3 position, float halfWidth = 0.5f,
                         entt::entity parent = entt::null);

/**
 * \brief Gives a node a mesh entity, which has no geometry.
 * \param registry The registry of the scene.
 * \param node The node that gets the mesh entity.
 * \return The mesh entity.
 */
entt::entity AddMeshEntity(entt::registry& registry, entt::entity node);

#pragma endregion

/**
 * \brief Makes the active camera of the editor: square, with a field of view of 90 degrees, looking down -Z.
 * \param registry The registry of the scene.
 * \param position Where the camera is, in the world.
 * \param farPlane How far the camera sees.
 * \return The camera.
 */
entt::entity MakeActiveEditorCamera(entt::registry& registry, glm::vec3 position = glm::vec3{0.f},
                                    float farPlane = 100.f);

}
