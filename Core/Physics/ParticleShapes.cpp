#include "ParticleShapes.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

#include <algorithm>

namespace {

#pragma region What can be made

bool IsValid(const Rope& rope) { return rope.Segments > 0 && rope.Length > 0.f && rope.Mass > 0.f && rope.Radius >= 0.f; }

bool IsValid(const Cloth& cloth) {
    return cloth.Segments.x > 0 && cloth.Segments.y > 0 && cloth.Size.x > 0.f && cloth.Size.y > 0.f && cloth.Mass > 0.f && cloth.Radius >= 0.f &&
           cloth.StretchCompliance >= 0.f && cloth.ShearCompliance >= 0.f && cloth.BendCompliance >= 0.f;
}

bool IsValid(const LooseParticles& particles) {
    return particles.Counts.x > 0 && particles.Counts.y > 0 && particles.Counts.z > 0 && particles.Radius > 0.f && particles.Mass > 0.f;
}

#pragma endregion

#pragma region Cloth

// The first row is the edge at the entity.
void AddClothParticles(ParticleShape& shape, const Cloth& cloth, const glm::vec2 spacing) {
    const auto columns{cloth.Segments.x + 1};
    const auto rows{cloth.Segments.y + 1};
    // The mass is shared by all the particles: what the fixed ones weigh is held by their pins.
    const auto inverseMass{static_cast<float>(columns * rows) / cloth.Mass};
    for (uint32_t row{0}; row < rows; ++row) {
        for (uint32_t column{0}; column < columns; ++column) {
            shape.Positions.emplace_back((static_cast<float>(column) - static_cast<float>(cloth.Segments.x) * 0.5f) * spacing.x, 0.f,
                                         static_cast<float>(row) * spacing.y);
            const auto isCorner{column == 0 || column == cloth.Segments.x};
            const auto isPinned{row == 0 && (cloth.Pins == ClothPins::Edge || (cloth.Pins == ClothPins::Corners && isCorner))};
            shape.InverseMasses.push_back(isPinned ? 0.f : inverseMass);
        }
    }
}

void AddClothConstraints(ParticleShape& shape, const Cloth& cloth) {
    const auto columns{cloth.Segments.x + 1};
    const auto rows{cloth.Segments.y + 1};
    const auto particleAt{[columns](const uint32_t column, const uint32_t row) { return row * columns + column; }};
    const auto link{[&](const uint32_t first, const uint32_t second, const float compliance) {
        shape.Constraints.push_back({.First = first,
                                     .Second = second,
                                     .RestLength = glm::distance(shape.Positions[first], shape.Positions[second]),
                                     .Compliance = compliance});
    }};
    for (uint32_t row{0}; row < rows; ++row) {
        for (uint32_t column{0}; column < columns; ++column) {
            const auto hasNextColumn{column + 1 < columns};
            const auto hasNextRow{row + 1 < rows};
            // Threads.
            if (hasNextColumn) {
                link(particleAt(column, row), particleAt(column + 1, row), cloth.StretchCompliance);
            }
            if (hasNextRow) {
                link(particleAt(column, row), particleAt(column, row + 1), cloth.StretchCompliance);
            }
            // Shear.
            if (hasNextColumn && hasNextRow) {
                link(particleAt(column, row), particleAt(column + 1, row + 1), cloth.ShearCompliance);
                link(particleAt(column + 1, row), particleAt(column, row + 1), cloth.ShearCompliance);
            }
            // Bending.
            if (column + 2 < columns) {
                link(particleAt(column, row), particleAt(column + 2, row), cloth.BendCompliance);
            }
            if (row + 2 < rows) {
                link(particleAt(column, row), particleAt(column, row + 2), cloth.BendCompliance);
            }
        }
    }
}

#pragma endregion

}

namespace VE::ParticleShapes {

#pragma region From a description

std::optional<ParticleShape> Make(const Rope& rope) {
    if (!IsValid(rope)) {
        return std::nullopt;
    }
    const auto segmentLength{rope.Length / static_cast<float>(rope.Segments)};
    // Its segments overlap: SelfDistance instead of colliding with itself. See Docs/Physics.md.
    ParticleShape shape{
        .Collision = {.Radius = rope.Radius, .WithEachOther = false, .SelfDistance = rope.CollidesWithItself ? segmentLength : 0.f}};
    for (uint32_t i{0}; i <= rope.Segments; ++i) {
        shape.Positions.emplace_back(segmentLength * static_cast<float>(i), 0.f, 0.f);
        // The first one hangs from the entity; the mass is shared by the others.
        shape.InverseMasses.push_back(i == 0 ? 0.f : static_cast<float>(rope.Segments) / rope.Mass);
        if (i > 0) {
            shape.Constraints.push_back({.First = i - 1, .Second = i, .RestLength = segmentLength, .Compliance = rope.Compliance});
        }
    }
    return shape;
}

std::optional<ParticleShape> Make(const Cloth& cloth) {
    if (!IsValid(cloth)) {
        return std::nullopt;
    }
    const auto spacing{cloth.Size / glm::vec2{cloth.Segments}};
    // SelfDistance instead of colliding with itself. See Docs/Physics.md.
    ParticleShape shape{
        .Collision = {.Radius = cloth.Radius, .WithEachOther = false, .SelfDistance = cloth.CollidesWithItself ? std::min(spacing.x, spacing.y) : 0.f}};
    AddClothParticles(shape, cloth, spacing);
    AddClothConstraints(shape, cloth);
    return shape;
}

std::optional<ParticleShape> Make(const LooseParticles& particles) {
    if (!IsValid(particles)) {
        return std::nullopt;
    }
    // A little apart, so that they do not start in contact.
    const auto spacing{2.2f * particles.Radius};
    const auto center{(glm::vec3{particles.Counts} - 1.f) * 0.5f};

    ParticleShape shape{.Collision = {.Radius = particles.Radius, .WithEachOther = true}};
    for (uint32_t x{0}; x < particles.Counts.x; ++x) {
        for (uint32_t y{0}; y < particles.Counts.y; ++y) {
            for (uint32_t z{0}; z < particles.Counts.z; ++z) {
                shape.Positions.push_back((glm::vec3{x, y, z} - center) * spacing);
            }
        }
    }
    shape.InverseMasses.assign(shape.Positions.size(), 1.f / particles.Mass);
    return shape;
}

#pragma endregion

#pragma region For a solver

std::vector<glm::vec3> PlaceParticles(const ParticleShape& shape, const Transform& world, const glm::vec3 origin) {
    auto positions{shape.Positions};
    for (auto& position : positions) {
        position = world.Position + world.Rotation * position - origin;
    }
    return positions;
}

std::vector<DistanceConstraint> LinkParticles(const ParticleShape& shape, const uint32_t firstParticle) {
    auto constraints{shape.Constraints};
    for (auto& constraint : constraints) {
        constraint.First += firstParticle;
        constraint.Second += firstParticle;
    }
    return constraints;
}

#pragma endregion

}
