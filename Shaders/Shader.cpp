#include "Shader.h"

#include "ShaderUtils.h"

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace {

// Editors on Windows like to save files with a UTF-8 byte order mark, which GLSL compilers reject.
std::string StripUtf8Bom(std::string source) {
    if (source.starts_with("\xEF\xBB\xBF")) {
        source.erase(0, 3);
    }
    return source;
}

std::string ReadFile(const std::string& path) {
    std::ifstream file{};
    file.exceptions(std::ifstream::failbit | std::ifstream::badbit);
    try {
        file.open(path);
        std::stringstream stream{};
        stream << file.rdbuf();
        return StripUtf8Bom(stream.str());
    } catch (const std::ifstream::failure& e) {
        throw std::runtime_error{"Failed to read shader file: " + path + " (" + e.what() + ")"};
    }
}

}

Shader::Shader(const std::string& vertexShaderRelativePath, const std::string& fragmentShaderRelativePath) {
    // Both files are read before creating anything on the GPU: the constructor throws if one is missing.
    const auto vertexShaderCode{ReadFile(vertexShaderRelativePath)};
    const auto fragmentShaderCode{ReadFile(fragmentShaderRelativePath)};
    _link({{GL_VERTEX_SHADER, vertexShaderCode}, {GL_FRAGMENT_SHADER, fragmentShaderCode}});
}

Shader::Shader(const std::string& computeShaderPath) {
    _link({{GL_COMPUTE_SHADER, ReadFile(computeShaderPath)}});
}

Shader::~Shader() {
    DeleteProgram();
}

void Shader::DeleteProgram() const {
    glDeleteProgram(_programID);
}

GLint Shader::_uniformLocation(const std::string& name) const {
    const auto it{_locationCache.find(name)};
    if (it != _locationCache.end()) return it->second;
    const GLint loc{glGetUniformLocation(_programID, name.c_str())};
    _locationCache.emplace(name, loc);
    return loc;
}

void Shader::SetUniformVec3(const std::string& uniformName, const float x, const float y, const float z) const {
    glUniform3f(_uniformLocation(uniformName), x, y, z);
}

void Shader::SetUniformVec3(const std::string& uniformName, const glm::vec3 vector) const {
    glUniform3fv(_uniformLocation(uniformName), static_cast<GLsizei>(1), &vector.x);
}

void Shader::SetUniformVec4(const std::string& uniformName, const float x, const float y, const float z, const float w) const {
    glUniform4f(_uniformLocation(uniformName), x, y, z, w);
}

void Shader::SetUniformVec4(const std::string& uniformName, const glm::vec4& vector) const {
    glUniform4fv(_uniformLocation(uniformName), static_cast<GLsizei>(1), &vector.x);
}

void Shader::SetUniformQuat(const std::string& uniformName, const glm::quat& quaternion) const {
    glUniform4fv(_uniformLocation(uniformName), static_cast<GLsizei>(1), &quaternion.x);
}

void Shader::SetUniformMat4(const std::string& uniformName, const glm::mat4& matrix) const {
    glUniformMatrix4fv(_uniformLocation(uniformName), static_cast<GLsizei>(1), false, &matrix[0][0]);
}

void Shader::SetUniformFloat(const std::string& uniformName, const float value) const {
    glUniform1f(_uniformLocation(uniformName), value);
}

void Shader::SetUniformInt(const std::string& uniformName, const int value) const {
    glUniform1i(_uniformLocation(uniformName), value);
}

void Shader::SetUniformUint(const std::string& uniformName, const uint32_t value) const {
    glUniform1ui(_uniformLocation(uniformName), value);
}

void Shader::SetUniformVec4Array(const std::string& uniformName, const std::span<const glm::vec4> vectors) const {
    glUniform4fv(_uniformLocation(uniformName), static_cast<GLsizei>(vectors.size()), &vectors.front().x);
}

void Shader::SetBool(const std::string& uniformName, const bool value) const {
    glUniform1i(_uniformLocation(uniformName), value);
}

void Shader::UseProgram() const {
    glUseProgram(_programID);
}

void Shader::_link(const std::initializer_list<std::pair<GLenum, std::string>> stages) {
    _programID = glCreateProgram();

    std::vector<GLuint> shaders{};
    for (const auto& [type, code] : stages) {
        const auto shader{glCreateShader(type)};
        const auto* const source{code.c_str()};
        glShaderSource(shader, 1, &source, nullptr);
        glCompileShader(shader);
        ShaderUtils::CheckShaderCompileErrors(shader);
        glAttachShader(_programID, shader);
        shaders.push_back(shader);
    }

    glLinkProgram(_programID);
    ShaderUtils::CheckProgramLinkingErrors(_programID);

    for (const auto shader : shaders) {
        glDeleteShader(shader);
    }
}
