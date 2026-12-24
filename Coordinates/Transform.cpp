#include "Transform.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

namespace {

// 0 along the axes where the divisor is: whatever the answer is, it is lost there.
glm::vec3 DivideOrZero(const glm::vec3 vector, const glm::vec3 divisor) {
    const auto isZero{glm::equal(divisor, glm::vec3{0.f})};
    return glm::mix(vector / glm::mix(divisor, glm::vec3{1.f}, isZero), glm::vec3{0.f}, isZero);
}

}

Transform::Transform(const glm::vec3 position, const glm::quat rotation, const glm::vec3 scale) : Position{position}, Rotation{rotation}, Scale{scale} {}

Transform::Transform(const glm::vec3 position, const glm::quat rotation, const float scale) : Transform{position, rotation, glm::vec3{scale}} {}

#pragma region Composition

Transform Transform::Cumulate(const Transform& otherTransform) const {
    return Transform{TransformPosition(otherTransform.Position), Rotation * otherTransform.Rotation, Scale * otherTransform.Scale};
}

Transform Transform::RelativeTo(const Transform& parent) const {
    const auto toParent{glm::inverse(parent.Rotation)};
    return Transform{DivideOrZero(toParent * (Position - parent.Position), parent.Scale), toParent * Rotation, DivideOrZero(Scale, parent.Scale)};
}

Transform Transform::InvertWithoutScale() const {
    const auto rotation{glm::inverse(Rotation)};
    return Transform{rotation * -Position, rotation};
}

#pragma endregion

#pragma region Conversions

glm::vec3 Transform::TransformPosition(const glm::vec3 position) const {
    return Rotation * (position * Scale) + Position;
}

glm::mat4 Transform::ToMatrix() const {
    const auto translation{glm::translate(glm::mat4{1.f}, Position)};
    const auto rotation{glm::mat4_cast(Rotation)};
    const auto scale{glm::scale(glm::mat4{1.f}, Scale)};

    return translation * rotation * scale;
}

#pragma endregion
