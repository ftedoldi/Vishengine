#include "ShaderUtils.h"

#include <glad/gl.h>

#include <cstddef>

namespace ShaderUtils {

#pragma region Errors

std::optional<std::string> GetCompileError(const uint32_t shader) {
    GLint isCompiled{GL_FALSE};
    glGetShaderiv(shader, GL_COMPILE_STATUS, &isCompiled);
    if (isCompiled == GL_TRUE) {
        return std::nullopt;
    }
    GLint length{0};
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
    // Parentheses: with braces it would be a string of two characters.
    std::string log(static_cast<std::size_t>(length), '\0');
    GLsizei written{0};
    glGetShaderInfoLog(shader, length, &written, log.data());
    log.resize(static_cast<std::size_t>(written));
    return log;
}

std::optional<std::string> GetLinkError(const uint32_t program) {
    GLint isLinked{GL_FALSE};
    glGetProgramiv(program, GL_LINK_STATUS, &isLinked);
    if (isLinked == GL_TRUE) {
        return std::nullopt;
    }
    GLint length{0};
    glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
    std::string log(static_cast<std::size_t>(length), '\0');
    GLsizei written{0};
    glGetProgramInfoLog(program, length, &written, log.data());
    log.resize(static_cast<std::size_t>(written));
    return log;
}

#pragma endregion

}
