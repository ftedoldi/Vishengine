#include "CoordinateUtils.h"

#include "Components/BoundingBox.h"
#include "Components/Transforms/WorldTransform.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cmath>

namespace CoordUtils {

    Box TransformBox(const Box& box, const Transform& transform) {
        // The extent along each world axis is the sum of the projections of the rotated local axes: much cheaper than
        // transforming the 8 vertices.
        const auto center{transform.TransformPosition(box.GetCenter())};
        const auto localExtent{box.GetExtent() * std::abs(transform.Scale)};
        const glm::mat3 rotation{glm::mat3_cast(transform.Rotation)};
        const auto extent{glm::abs(rotation[0]) * localExtent.x + glm::abs(rotation[1]) * localExtent.y + glm::abs(rotation[2]) * localExtent.z};
        return Box{center - extent, center + extent};
    }

    Box ComputeWorldSpaceBox(const entt::entity entity, entt::registry& registry) {
        return TransformBox(registry.get<BoundingBox>(entity).Box, registry.get<WorldTransform>(entity).Value);
    }

    glm::vec3 RotateVectorByQuaternion(const glm::quat quaternion, const glm::vec3 vector) {
        const glm::quat quatPoint{vector.x, vector.y, vector.z, 0.f};

        const glm::quat partialQuatMultiply{quaternion * quatPoint};
        const glm::quat result{partialQuatMultiply * glm::inverse(quaternion)};

        return {result.x, result.y, result.z};
    }
}