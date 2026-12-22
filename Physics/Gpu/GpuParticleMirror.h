#pragma once

#include "Physics/Particles/ParticleRange.h"
#include "Physics/Particles/ParticleSolver.h"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

/// @brief What the CPU knows of the particles of a GpuParticleSolver, and how the shaders read it. No GPU: see GpuParticleBuffers.
class GpuParticleMirror {
public:
#pragma region Particles

    /// @brief The new places hold still, fixed particles that do not collide.
    void Grow(uint32_t capacity);

    /// @brief Puts an object in its places, at rest.
    /// @param group The particles of a group do not collide with each other. 0 is no group: they collide with everything.
    void Add(ParticleRange particles, std::span<const glm::vec3> positions, std::span<const float> inverseMasses, ParticleCollision collision, uint32_t group);

    /// @brief Its places hold still, fixed particles that do not collide.
    void Remove(ParticleRange particles);

#pragma endregion

#pragma region Moving

    void SetPosition(uint32_t particle, glm::vec3 position);

    /// @param positions Of all the particles, as they are on the GPU: the fourth number is left out.
    void SetPositions(std::span<const glm::vec4> positions);

    /// @param positions Of all the particles, as they are on the GPU: the fourth number is left out.
    void SetPreviousPositions(std::span<const glm::vec4> positions);

    /// @brief Moves the positions and the previous ones.
    void Translate(glm::vec3 offset);

#pragma endregion

#pragma region Packing

    /// @brief The positions of some particles, and their inverse masses.
    [[nodiscard]] std::vector<glm::vec4> PackPositions(ParticleRange particles) const;

    /// @brief The previous positions of some particles, and their inverse masses.
    [[nodiscard]] std::vector<glm::vec4> PackPreviousPositions(ParticleRange particles) const;

    /// @brief No velocity, and the radius of some particles.
    [[nodiscard]] std::vector<glm::vec4> PackStillVelocities(ParticleRange particles) const;

    /// @brief VE::GpuParticle::LinksPerParticle numbers for each of some particles that are at rest: see ParticleCells.glsl.
    [[nodiscard]] std::vector<uint32_t> PackLinks(ParticleRange particles) const;

#pragma endregion

#pragma region Getters

    /// @brief Used and free places.
    [[nodiscard]] std::size_t GetCount() const;

    [[nodiscard]] std::span<const glm::vec3> GetPositions() const;

    [[nodiscard]] std::span<const glm::vec3> GetPreviousPositions() const;

    /// @brief 0 for the fixed particles.
    [[nodiscard]] std::span<const float> GetInverseMasses() const;

    /// @brief 0 for the ones that do not collide.
    [[nodiscard]] std::span<const float> GetRadii() const;

    /// @brief 0 for the ones that collide with everything.
    [[nodiscard]] std::span<const uint32_t> GetGroups() const;

    /// @brief 0 for the ones that go through their own object.
    [[nodiscard]] std::span<const float> GetSelfDistances() const;

#pragma endregion

private:
    std::vector<glm::vec3> _positions{};

    std::vector<glm::vec3> _previousPositions{};

    std::vector<float> _inverseMasses{};

    std::vector<float> _radii{};

    std::vector<uint32_t> _groups{};

    std::vector<float> _selfDistances{};
};
