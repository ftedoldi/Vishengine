#include "ShadowCascadeSystem.h"

#include "Components/Camera/ActiveCameraTag.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/ShadowCascade.h"
#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/ProjectionUtils.h"
#include "Coordinates/Transform.h"
#include "Shaders/GlslShaders/Common/DepthRange.h"
#include "Shaders/GlslShaders/Common/SceneConstants.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace {

using VE::Scene::ShadowCascadeCount;
using VE::Scene::ShadowFade;
using VE::Scene::ShadowMapSize;

// How much the parts of the view grow with the distance: 0 for parts of the same length, 1 for each as many times as long as the one before.
constexpr float SplitGrowth{0.8f};

// The radius of a map is a multiple of it, in world units: rounding does not change its size from a frame to the next.
constexpr float RadiusStep{1.f / 16.f};

// A corner of what a camera sees, in its space, near and far: every corner is as far from its axis, whatever the projection.
struct ViewCorner {
    glm::vec3 Near{};
    glm::vec3 Far{};
};

// In the space of a camera, on its axis.
struct Sphere {
    float Distance{};
    float Radius{};
};

ViewCorner FindCorner(const glm::mat4& projection) {
    const auto inverse{glm::inverse(projection)};
    const auto unproject{[&inverse](const float depth) {
        const auto point{inverse * glm::vec4{1.f, 1.f, depth, 1.f}};
        return glm::vec3{point} / point.w;
    }};
    return {.Near = unproject(VE::DepthRange::NearestDepth), .Far = unproject(VE::DepthRange::FarthestDepth)};
}

// Where a part of the view ends, as a distance from the camera. The one before the first ends where the view begins.
float FindEnd(const uint32_t partCount, const float nearDistance, const float farDistance) {
    const auto share{static_cast<float>(partCount) / static_cast<float>(ShadowCascadeCount)};
    return glm::mix(glm::mix(nearDistance, farDistance, share), nearDistance * std::pow(farDistance / nearDistance, share), SplitGrowth);
}

// The smallest sphere around the part of the view between two distances: it stays the same when the camera turns.
Sphere FitSphere(const ViewCorner& corner, const float begin, const float end) {
    const auto findAxisDistance{[&corner](const float distance) {
        const auto share{(distance + corner.Near.z) / (corner.Near.z - corner.Far.z)};
        return glm::length(glm::vec2{glm::mix(corner.Near, corner.Far, share)});
    }};
    const auto beginAxisDistance{findAxisDistance(begin)};
    const auto endAxisDistance{findAxisDistance(end)};
    // As far from the corners of both ends, but not beyond the far one.
    const auto center{(end * end + endAxisDistance * endAxisDistance - begin * begin - beginAxisDistance * beginAxisDistance) / (2.f * (end - begin))};
    const auto distance{std::clamp(center, begin, end)};
    return {.Distance = distance, .Radius = std::max(glm::length(glm::vec2{end - distance, endAxisDistance}), glm::length(glm::vec2{distance - begin, beginAxisDistance}))};
}

Sphere FitCascade(const ViewCorner& corner, const uint32_t index, const float range) {
    const auto nearDistance{-corner.Near.z};
    const auto farDistance{std::max(std::min(-corner.Far.z, range), nearDistance + RadiusStep)};
    const auto sphere{FitSphere(corner, FindEnd(index, nearDistance, farDistance), FindEnd(index + 1, nearDistance, farDistance))};
    // What it is made for stays out of its border, where its shadows fade.
    return {.Distance = sphere.Distance, .Radius = std::ceil(sphere.Radius / (1.f - ShadowFade) / RadiusStep) * RadiusStep};
}

// Moves a point to the corner of a texel, in the plane of the map: the same points of the world are drawn in every frame.
glm::vec3 SnapToTexels(const glm::vec3 point, const glm::quat lightRotation, const float texelSize) {
    auto inLight{glm::conjugate(lightRotation) * point};
    inLight.x = std::floor(inLight.x / texelSize) * texelSize;
    inLight.y = std::floor(inLight.y / texelSize) * texelSize;
    return lightRotation * inLight;
}

}

void ShadowCascadeSystem::Update(entt::registry& registry) {
    const auto cameras{registry.view<const ActiveCameraTag, const WorldTransform, const Projection>()};
    if (cameras.begin() == cameras.end()) {
        return;
    }
    const auto camera{*cameras.begin()};
    const auto& cameraTransform{cameras.get<const WorldTransform>(camera).Value};
    const auto corner{FindCorner(cameras.get<const Projection>(camera).Matrix)};

    const auto lights{registry.view<const DirectionalLight, const WorldTransform>()};
    registry.view<const ShadowCascade, ViewTransform, Projection>().each([&](const ShadowCascade& cascade, ViewTransform& viewTransform, Projection& projection) {
        if (!lights.contains(cascade.Light)) {
            return;
        }
        const auto& [light, lightTransform]{lights.get(cascade.Light)};
        const auto rotation{lightTransform.Value.Rotation};
        const auto [distance, radius]{FitCascade(corner, cascade.Index, light.ShadowRange)};
        const auto center{SnapToTexels(cameraTransform.Position + cameraTransform.Rotation * glm::vec3{0.f, 0.f, -distance}, rotation,
                                       2.f * radius / static_cast<float>(ShadowMapSize))};
        // From further towards the light, for what casts its shadow into the view from out of it.
        const auto backDistance{radius + light.ShadowRange};
        viewTransform.Value = Transform{center + rotation * glm::vec3{0.f, 0.f, backDistance}, rotation}.InvertWithoutScale();
        projection.Matrix = ProjectionUtils::MakeOrthographic(-radius, radius, -radius, radius, 0.f, backDistance + radius);
    });
}
