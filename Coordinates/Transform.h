#pragma once

#include "glm/gtc/quaternion.hpp"
#include "glm/glm.hpp"

struct Transform {
    explicit Transform(glm::vec3 position = {0.f, 0.f, 0.f}, glm::quat rotation = {0.f, 0.f, 0.f, 1.f}, float scale = 1.f);

#pragma region Composition

    [[nodiscard]] Transform Cumulate(const Transform& otherTransform) const;

    [[nodiscard]] Transform Invert() const;

#pragma endregion

#pragma region Conversions

    [[nodiscard]] glm::vec3 TransformPosition(glm::vec3 position) const;

    [[nodiscard]] glm::mat4 ToMatrix() const;

#pragma endregion

    glm::vec3 Position{};

    glm::quat Rotation{};

    float Scale{1.f};
};
