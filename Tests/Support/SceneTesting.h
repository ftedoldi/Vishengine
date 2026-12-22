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

// Helpers to build small scenes.
namespace SceneTesting {

#pragma region Nodes

// A scene node like the ones created by ModelLoader (without meshes), marked as dirty.
entt::entity MakeNode(entt::registry& registry, const Transform& relativeTransform = Transform{},
                      entt::entity parent = entt::null);

// A node at position with a box of the given half width.
entt::entity MakeBoxNode(entt::registry& registry, glm::vec3 position, float halfWidth = 0.5f,
                         entt::entity parent = entt::null);

// Adds a mesh entity owned by node (it has no Mesh component: no GPU data is involved).
entt::entity AddMeshEntity(entt::registry& registry, entt::entity node);

#pragma endregion

// A 90 degrees FOV, square editor camera looking down -Z.
entt::entity MakeActiveEditorCamera(entt::registry& registry, glm::vec3 position = glm::vec3{0.f},
                                    float farPlane = 100.f);

}
