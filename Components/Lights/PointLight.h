#pragma once

#include "Core/Reflection/Annotations.h"

#include <glm/glm.hpp>

struct VE_COMPONENT(.Category = VE::Reflection::ComponentCategory::Light) PointLight {
    VE_FIELD(.IsColor = true)
    glm::vec3 Diffuse{};
    VE_FIELD(.IsColor = true)
    glm::vec3 Specular{};
    VE_FIELD(.IsColor = true)
    glm::vec3 Ambient{};

    VE_FIELD(.Speed = 0.01f, .Min = 0.f, .Max = 10.f)
    float Constant{1.f};
    VE_FIELD(.Speed = 0.001f, .Min = 0.f, .Max = 10.f, .Format = "%.4f")
    float Linear{0.09f};
    VE_FIELD(.Speed = 0.001f, .Min = 0.f, .Max = 10.f, .Format = "%.4f")
    float Quadratic{0.032f};
};
