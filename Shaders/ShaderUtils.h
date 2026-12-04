#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace ShaderUtils {

#pragma region Errors

// What the compiler said, if the shader did not compile.
[[nodiscard]] std::optional<std::string> GetCompileError(uint32_t shader);

// What the linker said, if the program did not link.
[[nodiscard]] std::optional<std::string> GetLinkError(uint32_t program);

#pragma endregion

}
