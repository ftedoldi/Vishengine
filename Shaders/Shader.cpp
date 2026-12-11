#include "Shader.h"

#include "Platform/Paths.h"
#include "ShaderUtils.h"

#include <glad/gl.h>

#include <format>
#include <fstream>
#include <ranges>
#include <sstream>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

// The header uses its own types, so that it needs no OpenGL: these are the same as the ones of OpenGL.
static_assert(std::is_same_v<GLint, int32_t>);

GLenum ToGl(const ShaderStage stage) {
    switch (stage) {
        case ShaderStage::Vertex:   return GL_VERTEX_SHADER;
        case ShaderStage::Fragment: return GL_FRAGMENT_SHADER;
        case ShaderStage::Compute:  return GL_COMPUTE_SHADER;
    }
    std::unreachable();
}

// Editors on Windows like to save files with a UTF-8 byte order mark, which GLSL compilers reject.
std::string StripUtf8Bom(std::string source) {
    if (source.starts_with("\xEF\xBB\xBF")) {
        source.erase(0, 3);
    }
    return source;
}

std::string ReadFile(const std::filesystem::path& path) {
    std::ifstream file{};
    file.exceptions(std::ifstream::failbit | std::ifstream::badbit);
    try {
        file.open(path);
        std::stringstream stream{};
        stream << file.rdbuf();
        return StripUtf8Bom(stream.str());
    } catch (const std::ifstream::failure& e) {
        throw std::runtime_error{std::format("Failed to read shader file: {} ({})", Paths::ToUtf8(path), e.what())};
    }
}

// How deep the files that include files can go: deeper, one of them includes itself.
constexpr uint32_t MaxIncludeDepth{8};

// The code of a file, with what it includes in place of each line that is #include "Name.glsl": GLSL has no includes of its own.
// The name is of a file next to the one that includes it. A #line around what is included keeps the numbers that the compiler
// gives to the lines the ones of their files, with the number of the file after them: 0 for the one that is compiled, then one
// more for each file that is included, in the order they are met.
// fileCount: how many files were read so far.
std::string ReadSource(const std::filesystem::path& path, uint32_t& fileCount, const uint32_t depth = 0) {
    constexpr std::string_view directive{"#include"};
    if (depth > MaxIncludeDepth) {
        throw std::runtime_error{std::format("Shader file includes itself: {}", Paths::ToUtf8(path))};
    }
    const auto file{fileCount++};
    std::istringstream lines{ReadFile(path)};
    std::string source{};
    std::string line{};
    for (uint32_t number{1}; std::getline(lines, line); ++number) {
        const auto start{line.find_first_not_of(" \t")};
        if (start == std::string::npos || !std::string_view{line}.substr(start).starts_with(directive)) {
            source += line + '\n';
            continue;
        }
        const auto open{line.find('"', start)};
        const auto close{open == std::string::npos ? open : line.find('"', open + 1)};
        if (close == std::string::npos) {
            throw std::runtime_error{std::format("Shader include without a file name between quotes: {} (line {})", Paths::ToUtf8(path), number)};
        }
        const auto included{path.parent_path() / line.substr(open + 1, close - open - 1)};
        source += std::format("#line 1 {}\n", fileCount);
        source += ReadSource(included, fileCount, depth + 1);
        source += std::format("#line {} {}\n", number + 1, file);
    }
    return source;
}

}

Shader::Shader(const std::filesystem::path& vertexShaderPath, const std::filesystem::path& fragmentShaderPath) {
    _link({{ShaderStage::Vertex, vertexShaderPath}, {ShaderStage::Fragment, fragmentShaderPath}});
}

Shader::Shader(const std::filesystem::path& computeShaderPath) {
    _link({{ShaderStage::Compute, computeShaderPath}});
}

Shader::~Shader() {
    DeleteProgram();
}

#pragma region Program

void Shader::UseProgram() const {
    glUseProgram(_programID);
}

void Shader::DeleteProgram() const {
    glDeleteProgram(_programID);
}

#pragma endregion

#pragma region Uniforms

void Shader::SetUniformVec3(const std::string_view uniformName, const float x, const float y, const float z) const {
    glUniform3f(_uniformLocation(uniformName), x, y, z);
}

void Shader::SetUniformVec3(const std::string_view uniformName, const glm::vec3 vector) const {
    glUniform3fv(_uniformLocation(uniformName), static_cast<GLsizei>(1), &vector.x);
}

void Shader::SetUniformVec4(const std::string_view uniformName, const float x, const float y, const float z, const float w) const {
    glUniform4f(_uniformLocation(uniformName), x, y, z, w);
}

void Shader::SetUniformVec4(const std::string_view uniformName, const glm::vec4 vector) const {
    glUniform4fv(_uniformLocation(uniformName), static_cast<GLsizei>(1), &vector.x);
}

void Shader::SetUniformQuat(const std::string_view uniformName, const glm::quat quaternion) const {
    glUniform4fv(_uniformLocation(uniformName), static_cast<GLsizei>(1), &quaternion.x);
}

void Shader::SetUniformMat4(const std::string_view uniformName, const glm::mat4& matrix) const {
    glUniformMatrix4fv(_uniformLocation(uniformName), static_cast<GLsizei>(1), false, &matrix[0][0]);
}

void Shader::SetUniformFloat(const std::string_view uniformName, const float value) const {
    glUniform1f(_uniformLocation(uniformName), value);
}

void Shader::SetUniformInt(const std::string_view uniformName, const int value) const {
    glUniform1i(_uniformLocation(uniformName), value);
}

void Shader::SetUniformUint(const std::string_view uniformName, const uint32_t value) const {
    glUniform1ui(_uniformLocation(uniformName), value);
}

void Shader::SetUniformVec4Array(const std::string_view uniformName, const std::span<const glm::vec4> vectors) const {
    glUniform4fv(_uniformLocation(uniformName), static_cast<GLsizei>(vectors.size()), &vectors.front().x);
}

void Shader::SetBool(const std::string_view uniformName, const bool value) const {
    glUniform1i(_uniformLocation(uniformName), value);
}

#pragma endregion

uint64_t Shader::UniformNameHash::operator()(const std::string_view name) const noexcept {
    return ankerl::unordered_dense::hash<std::string_view>{}(name);
}

int32_t Shader::_uniformLocation(const std::string_view name) const {
    if (const auto it{_locationCache.find(name)}; it != _locationCache.end()) {
        return it->second;
    }
    // Only the first time: OpenGL wants a name that ends with a zero, and the cache keeps it.
    std::string ownedName{name};
    const GLint location{glGetUniformLocation(_programID, ownedName.c_str())};
    _locationCache.emplace(std::move(ownedName), location);
    return location;
}

void Shader::_link(const std::initializer_list<std::pair<ShaderStage, std::filesystem::path>> stages) {
    // Every file is read before creating anything on the GPU: a missing one throws from here.
    std::vector<std::string> sources{};
    std::string paths{};
    for (const auto& [_, path] : stages) {
        uint32_t fileCount{0};
        sources.push_back(ReadSource(path, fileCount));
        paths += (paths.empty() ? "" : ", ") + Paths::ToUtf8(path);
    }

    _programID = glCreateProgram();

    std::vector<GLuint> shaders{};
    std::string error{};
    for (const auto& [stage, code] : std::views::zip(stages, sources)) {
        const auto shader{glCreateShader(ToGl(stage.first))};
        shaders.push_back(shader);
        const auto* const source{code.c_str()};
        glShaderSource(shader, 1, &source, nullptr);
        glCompileShader(shader);
        if (const auto log{ShaderUtils::GetCompileError(shader)}) {
            error = std::format("Shader compilation failed: {}\n{}", Paths::ToUtf8(stage.second), *log);
            break;
        }
        glAttachShader(_programID, shader);
    }

    if (error.empty()) {
        glLinkProgram(_programID);
        if (const auto log{ShaderUtils::GetLinkError(_programID)}) {
            error = std::format("Shader program linking failed: {}\n{}", paths, *log);
        }
    }

    for (const auto shader : shaders) {
        glDeleteShader(shader);
    }

    // The application cannot go on with a program that draws nothing. The destructor does not run when the constructor
    // throws, so the program is deleted here.
    if (!error.empty()) {
        glDeleteProgram(_programID);
        _programID = 0;
        throw std::runtime_error{error};
    }
}
