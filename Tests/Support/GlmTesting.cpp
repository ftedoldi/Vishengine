#include "GlmTesting.h"

namespace glm {

void PrintTo(const vec2& v, std::ostream* const os) {
    *os << "(" << v.x << ", " << v.y << ")";
}

void PrintTo(const vec3& v, std::ostream* const os) {
    *os << "(" << v.x << ", " << v.y << ", " << v.z << ")";
}

void PrintTo(const vec4& v, std::ostream* const os) {
    *os << "(" << v.x << ", " << v.y << ", " << v.z << ", " << v.w << ")";
}

void PrintTo(const quat& q, std::ostream* const os) {
    *os << "quat(" << q.x << ", " << q.y << ", " << q.z << ", w=" << q.w << ")";
}

}

namespace GlmTesting {

#pragma region Assertions

testing::AssertionResult Vec3Near(const char* const aText, const char* const bText, const char*,
                                  const glm::vec3& a, const glm::vec3& b, const float tolerance) {
    for (int i{0}; i < 3; ++i) {
        if (!(std::abs(a[i] - b[i]) <= tolerance)) {
            return testing::AssertionFailure() << aText << " = " << testing::PrintToString(a) << "\n"
                                               << bText << " = " << testing::PrintToString(b) << "\n"
                                               << "differ by more than " << tolerance;
        }
    }
    return testing::AssertionSuccess();
}

testing::AssertionResult RotationNear(const char* const aText, const char* const bText, const char*,
                                      const glm::quat& a, const glm::quat& b, const float tolerance) {
    if (!(std::abs(1.f - std::abs(glm::dot(a, b))) <= tolerance)) {
        return testing::AssertionFailure() << aText << " = " << testing::PrintToString(a) << "\n"
                                           << bText << " = " << testing::PrintToString(b) << "\n"
                                           << "are different rotations";
    }
    return testing::AssertionSuccess();
}

testing::AssertionResult Mat4Near(const char* const aText, const char* const bText, const char*,
                                  const glm::mat4& a, const glm::mat4& b, const float tolerance) {
    for (int column{0}; column < 4; ++column) {
        for (int row{0}; row < 4; ++row) {
            if (!(std::abs(a[column][row] - b[column][row]) <= tolerance)) {
                return testing::AssertionFailure() << aText << " and " << bText << " differ at column " << column << ", row " << row
                                                   << ": " << a[column][row] << " vs " << b[column][row];
            }
        }
    }
    return testing::AssertionSuccess();
}

#pragma endregion

}
