#pragma once

#include "Coordinates/Transform.h"
#include "Shaders/GlslShaders/Common/SceneConstants.h"

#include <entt/entt.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

/**
 * \brief What the shaders read of the lights, with the same layout as in Lights.glsl (std140): in the space of the view that
 *  is drawn, and with linear colors.
 */
namespace VE::Scene {

/**
 * \brief A light that comes from everywhere in the same direction.
 */
struct DirectionalLightData {
    glm::vec3 Direction{};
    float Padding0{};
    glm::vec3 Diffuse{};
    float Padding1{};
    glm::vec3 Specular{};
    float Padding2{};
};

/**
 * \brief A light that shines from a place: everywhere, or in a cone.
 */
struct PointLightData {
    glm::vec3 Position{};
    float Constant{};
    glm::vec3 Diffuse{};
    float Linear{};
    glm::vec3 Specular{};
    float Quadratic{};

    /**
     * \brief Where its cone points. Without a length for a light that shines everywhere.
     */
    glm::vec3 Direction{};

    /**
     * \brief The cosine of the angle where its cone ends, -1 for a light that shines everywhere.
     */
    float ConeCosine{-1.f};

    /**
     * \brief How fast it fades at the border of its cone: 1 over the difference of the cosines of the two angles.
     */
    float ConeSharpness{1.f};
    glm::vec3 Padding{};
};

/**
 * \brief All the lights that shine in a view.
 */
struct LightsData {
    /**
     * \brief From the world to each shadow map: where it is read, from 0 to 1, and the depth to compare.
     */
    std::array<glm::mat4, ShadowCascadeCount> ShadowMatrices{};
    std::array<DirectionalLightData, MaxDirectionalLights> DirectionalLights{};
    std::array<PointLightData, MaxPointLights> PointLights{};

    /**
     * \brief How large a texel of each shadow map is, in the world.
     */
    glm::vec4 ShadowTexelSizes{};
    int32_t DirectionalLightCount{};
    int32_t PointLightCount{};

    /**
     * \brief The place of the light that casts the shadows among the directional ones, -1 when there is none.
     */
    int32_t ShadowLightIndex{-1};
    int32_t Padding{};
};

static_assert(sizeof(DirectionalLightData) == 48 && sizeof(PointLightData) == 80, "A light must match its std140 layout in Lights.glsl");
static_assert(offsetof(LightsData, DirectionalLights) == 256 && offsetof(LightsData, PointLights) == 448 &&
                  offsetof(LightsData, ShadowTexelSizes) == 1728 && offsetof(LightsData, DirectionalLightCount) == 1744,
              "LightsData must match its std140 layout in Lights.glsl");

/**
 * \brief The shadows of the light that casts them, as they are in its maps.
 */
struct CastShadows {
    /**
     * \brief The light, null when there are no shadows.
     */
    entt::entity Light{entt::null};

    /**
     * \brief What LightsData::ShadowMatrices has.
     */
    std::array<glm::mat4, ShadowCascadeCount> Matrices{};

    /**
     * \brief What LightsData::ShadowTexelSizes has.
     */
    glm::vec4 TexelSizes{};
};

/**
 * \brief The sun of a scene, for its sky.
 */
struct SunLight {
    /**
     * \brief Where it is, of length 1.
     */
    glm::vec3 ToSun{};

    /**
     * \brief The light that a white surface sends which faces it, linear.
     */
    glm::vec3 Color{};
};

/**
 * \brief Finds the sun of a scene: the directional light that casts the shadows.
 * \param registry The registry of the scene.
 * \return The sun, or none when no light has shadow maps.
 */
[[nodiscard]] std::optional<SunLight> FindSun(const entt::registry& registry);

/**
 * \brief Finds the lights of a scene as a view sees them. When they are too many some are left out, but never the one that
 *  casts the shadows.
 * \param registry The registry of the scene.
 * \param viewTransform From the world to the view.
 * \param shadows The shadows of the scene.
 * \return The lights.
 */
[[nodiscard]] LightsData FindLights(const entt::registry& registry, const Transform& viewTransform, const CastShadows& shadows);

}
