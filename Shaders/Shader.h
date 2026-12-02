#pragma once

#include <ankerl/unordered_dense.h>

#include <glad/gl.h>
#include <glm/ext/quaternion_float.hpp>
#include <glm/glm.hpp>

#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <utility>

class Shader {
public:
    Shader(const std::string& vertexShaderRelativePath, const std::string& fragmentShaderRelativePath);

    // A compute shader.
    explicit Shader(const std::string& computeShaderPath);

    ~Shader();

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;
    Shader(Shader&&) = delete;
    Shader& operator=(Shader&&) = delete;

    void UseProgram() const;

    void DeleteProgram() const;

    void SetUniformVec3(const std::string& uniformName, float x, float y, float z) const;

    void SetUniformVec3(const std::string& uniformName, glm::vec3 vector) const;

    void SetUniformVec4(const std::string& uniformName, float x, float y, float z, float w) const;

    void SetUniformVec4(const std::string& uniformName, const glm::vec4& vector) const;

    void SetUniformQuat(const std::string& uniformName, const glm::quat& quaternion) const;

    void SetUniformMat4(const std::string& uniformName, const glm::mat4& matrix) const;

    void SetUniformFloat(const std::string& uniformName, float value) const;

    void SetUniformInt(const std::string& uniformName, int value) const;

    void SetUniformUint(const std::string& uniformName, uint32_t value) const;

    void SetUniformVec4Array(const std::string& uniformName, std::span<const glm::vec4> vectors) const;

    void SetBool(const std::string& uniformName, bool value) const;

private:
    [[nodiscard]] GLint _uniformLocation(const std::string& name) const;

    uint32_t _programID{0};

    mutable ankerl::unordered_dense::map<std::string, GLint> _locationCache{};

    // Compiles the stages (type, and the file with the code) and links them. Throws if a file is missing, or if it does not
    // compile or link: the message says which file, and what the driver said.
    void _link(std::initializer_list<std::pair<GLenum, std::string>> stages);
};

