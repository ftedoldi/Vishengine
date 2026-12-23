#include "ParticleTesting.h"

#include "Physics/Constraints/DistanceConstraint.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <random>

namespace ParticleTesting {

#pragma region Objects

ParticleArrays MakeArrays(const std::vector<LoneParticle>& particles) {
    ParticleArrays arrays{};
    arrays.Resize(particles.size());
    for (auto i{0uz}; i < particles.size(); ++i) {
        arrays.Positions[i] = arrays.RestPositions[i] = particles[i].Position;
        arrays.Velocities[i] = particles[i].Velocity;
        arrays.InverseMasses[i] = particles[i].InverseMass;
        arrays.Radii[i] = particles[i].Radius;
        arrays.Groups[i] = particles[i].Group;
    }
    return arrays;
}

PlacedParticles PlaceBlock(const glm::vec3 center, const glm::uvec3 counts, const float spacing) {
    PlacedParticles placed{};
    for (uint32_t x{0}; x < counts.x; ++x) {
        for (uint32_t y{0}; y < counts.y; ++y) {
            for (uint32_t z{0}; z < counts.z; ++z) {
                placed.Positions.push_back(center + (glm::vec3{x, y, z} - (glm::vec3{counts} - 1.f) * 0.5f) * spacing);
            }
        }
    }
    placed.InverseMasses.assign(placed.Positions.size(), 1.f / BlockMass);
    return placed;
}

PlacedParticles PlaceTwoLayers(const float lowerHeight, const float upperHeight, const uint32_t side) {
    PlacedParticles placed{};
    for (const auto height : {lowerHeight, upperHeight}) {
        for (uint32_t x{0}; x < side; ++x) {
            for (uint32_t z{0}; z < side; ++z) {
                placed.Positions.emplace_back(0.1f * static_cast<float>(x), height, 0.1f * static_cast<float>(z));
                placed.InverseMasses.push_back(height == lowerHeight ? 0.f : 100.f);
            }
        }
    }
    return placed;
}

PlacedParticles PlaceUnevenBlock(const glm::uvec3 counts) {
    std::mt19937 random{7};
    std::uniform_real_distribution<float> jitter{-0.02f, 0.02f};
    PlacedParticles placed{};
    for (uint32_t x{0}; x < counts.x; ++x) {
        for (uint32_t y{0}; y < counts.y; ++y) {
            for (uint32_t z{0}; z < counts.z; ++z) {
                placed.Positions.emplace_back(static_cast<float>(x) * 0.22f + jitter(random), 0.15f + static_cast<float>(y) * 0.22f, static_cast<float>(z) * 0.22f + jitter(random));
            }
        }
    }
    placed.InverseMasses.assign(placed.Positions.size(), 20.f);
    return placed;
}

ParticleRange AddClothGrid(ParticleSolver& solver, const uint32_t side, const glm::vec3 corner, const ParticleCollision collision) {
    std::vector<glm::vec3> positions{};
    std::vector<float> inverseMasses{};
    for (uint32_t row{0}; row < side; ++row) {
        for (uint32_t column{0}; column < side; ++column) {
            positions.push_back(corner + 0.1f * glm::vec3{static_cast<float>(column), 0.f, static_cast<float>(row)});
            inverseMasses.push_back(row == 0 ? 0.f : 100.f);
        }
    }
    const auto particles{solver.AddParticles(positions, inverseMasses, collision)};
    std::vector<DistanceConstraint> constraints{};
    const auto link{[&](const uint32_t row, const uint32_t column, const uint32_t otherRow, const uint32_t otherColumn) {
        if (otherRow < side && otherColumn < side) {
            const auto first{row * side + column};
            const auto second{otherRow * side + otherColumn};
            constraints.push_back({.First = particles.First + first, .Second = particles.First + second,
                                   .RestLength = glm::distance(positions[first], positions[second])});
        }
    }};
    for (uint32_t row{0}; row < side; ++row) {
        for (uint32_t column{0}; column < side; ++column) {
            link(row, column, row, column + 1);
            link(row, column, row + 1, column);
            link(row, column, row + 1, column + 1);
            link(row, column + 1, row + 1, column);
            link(row, column, row, column + 2);
            link(row, column, row + 2, column);
        }
    }
    static_cast<void>(solver.AddDistanceConstraints(constraints));
    return particles;
}

Plane Slope(const float degrees) {
    return {.Normal = {std::sin(glm::radians(degrees)), std::cos(glm::radians(degrees)), 0.f}, .Distance = 0.f};
}

#pragma endregion

#pragma region Measures

float FastestSpeed(const std::span<const glm::vec3> velocities, const ParticleRange range) {
    auto fastest{0.f};
    for (const auto velocity : velocities.subspan(range.First, range.Count)) {
        fastest = std::max(fastest, glm::length(velocity));
    }
    return fastest;
}

float FastestUp(const std::span<const glm::vec3> velocities, const ParticleRange range) {
    auto fastest{0.f};
    for (const auto velocity : velocities.subspan(range.First, range.Count)) {
        fastest = std::max(fastest, velocity.y);
    }
    return fastest;
}

float ClosestTwo(const std::span<const glm::vec3> positions, const ParticleRange range) {
    auto closest{1e9f};
    for (auto i{range.First}; i < range.First + range.Count; ++i) {
        for (auto j{i + 1}; j < range.First + range.Count; ++j) {
            closest = std::min(closest, glm::distance(positions[i], positions[j]));
        }
    }
    return closest;
}

#pragma endregion

}
