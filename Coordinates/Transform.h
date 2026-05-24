#pragma once

#include "glm/detail/type_quat.hpp"
#include "glm/glm.hpp"

class Transform {
public:
    explicit Transform(glm::vec3 position = {0.f, 0.f, 0.f}, glm::quat rotation = {0.f, 0.f, 0.f, 1.f}, float scale = 1.f);

    [[nodiscard]] Transform Cumulate(const Transform& otherTransform) const;

    [[nodiscard]] Transform Invert() const;

    [[nodiscard]] glm::vec3 TransformPosition(glm::vec3 position) const;

    [[nodiscard]] glm::mat4 ToMatrix() const;

    glm::vec3 Position{};

    glm::quat Rotation{};

    float Scale{1.f};
};
