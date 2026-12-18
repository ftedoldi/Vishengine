#pragma once

#include "Platform/GlBuffer.h"
#include "Shaders/PushConstants.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <span>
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

#pragma region Push constants

    // Sends the values of the block PushConstants of the shader (VE::Bindings::PushConstantsBinding): the next dispatch reads them.
    template<VE::PushConstants::Block Constants>
    void SetPushConstants(const Constants& constants) const;

#pragma endregion

private:
    // Compiles the stages (type, and the file with the code) and links them. Throws if a file is missing, or if it does not
    // compile or link: the message says which file, and what the driver said.
    void _link(std::initializer_list<std::pair<ShaderStage, std::filesystem::path>> stages);

    void _sendPushConstants(std::span<const std::byte> bytes) const;

    uint32_t _programID{0};

    // Made by the first SetPushConstants, as most shaders have none.
    mutable GlBuffer _pushConstantsBuffer{};
};

template<VE::PushConstants::Block Constants>
void Shader::SetPushConstants(const Constants& constants) const {
    _sendPushConstants(std::as_bytes(std::span<const Constants>{&constants, 1}));
}

