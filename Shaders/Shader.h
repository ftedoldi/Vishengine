#pragma once

#include <ankerl/unordered_dense.h>

#include <glm/ext/quaternion_float.hpp>
#include <glm/glm.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <utility>

// The stages that a Shader is made of.
enum class ShaderStage { Vertex, Fragment, Compute };

class Shader {
public:
    Shader(const std::filesystem::path& vertexShaderPath, const std::filesystem::path& fragmentShaderPath);

    // A compute shader.
    explicit Shader(const std::filesystem::path& computeShaderPath);

    ~Shader();

    Shader(const Shader&) = delete;

    Shader& operator=(const Shader&) = delete;

    Shader(Shader&&) = delete;

    Shader& operator=(Shader&&) = delete;

#pragma region Program

    void UseProgram() const;

    void DeleteProgram() const;

#pragma endregion

#pragma region Uniforms

    void SetUniformVec3(std::string_view uniformName, float x, float y, float z) const;

    void SetUniformVec3(std::string_view uniformName, glm::vec3 vector) const;

    void SetUniformVec4(std::string_view uniformName, float x, float y, float z, float w) const;

    void SetUniformVec4(std::string_view uniformName, glm::vec4 vector) const;

    void SetUniformQuat(std::string_view uniformName, glm::quat quaternion) const;

    void SetUniformMat4(std::string_view uniformName, const glm::mat4& matrix) const;

    void SetUniformFloat(std::string_view uniformName, float value) const;

    void SetUniformInt(std::string_view uniformName, int value) const;

    void SetUniformUint(std::string_view uniformName, uint32_t value) const;

    void SetUniformVec4Array(std::string_view uniformName, std::span<const glm::vec4> vectors) const;

    void SetBool(std::string_view uniformName, bool value) const;

#pragma endregion

private:
    // Searches the cache with a view: a name written as a literal does not become a std::string at every call.
    struct UniformNameHash {
        using is_transparent = void;
        using is_avalanching = void;

        [[nodiscard]] uint64_t operator()(std::string_view name) const noexcept;
    };

    [[nodiscard]] int32_t _uniformLocation(std::string_view name) const;

    // Compiles the stages (type, and the file with the code) and links them. Throws if a file is missing, or if it does not
    // compile or link: the message says which file, and what the driver said.
    void _link(std::initializer_list<std::pair<ShaderStage, std::filesystem::path>> stages);

    uint32_t _programID{0};

    mutable ankerl::unordered_dense::map<std::string, int32_t, UniformNameHash, std::equal_to<>> _locationCache{};
};

