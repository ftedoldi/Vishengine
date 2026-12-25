#pragma once

#include "DataStructures/SpatialHash.h"
#include "Physics/Contacts/CandidateParticles.h"

#include <glm/vec3.hpp>

#include <concepts>
#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief The paths of the particles during a step, as points close to each other, and which of them are near a
 *  position. They are seen by who goes as most of the particles do.
 */
class ParticlePaths {
public:
    /**
     * \brief Takes the paths of a step, in place of the ones it had.
     * \param candidates The particles.
     */
    void Build(const CandidateParticles& candidates);

    /**
     * \brief Tells whether some particle has more than one point, so that it may be found more than once.
     * \return Whether there is one.
     */
    [[nodiscard]] bool HasSeveralPoints() const;

    /**
     * \brief Gives the points of the path of a particle.
     * \param index The index of the particle.
     * \return One point or more, in the order in which the particle goes through them.
     */
    [[nodiscard]] std::span<const glm::vec3> GetPoints(uint32_t index) const;

    /**
     * \brief Tells how far from its points a particle finds what it touches going straight.
     * \return The distance from the surface of the particle, in meters.
     */
    [[nodiscard]] float GetStraightReach() const;

    /**
     * \brief Tells how far from the places of ForEachStoppedPlace() a particle finds what it touches if it is stopped.
     * \return The distance from the surface of the particle, in meters.
     */
    [[nodiscard]] float GetStoppedReach() const;

    /**
     * \brief Calls a function for the particles without a group whose path is near a position. Some are further than
     *  asked, and one may be given once for each of its points.
     * \tparam Visit A callable that takes the index of a particle.
     * \param position The position to look around.
     * \param distance How far to look: the radius of a particle and one of the two reaches at the most.
     * \param visit Gets each particle, by its index.
     */
    template<std::invocable<uint32_t> Visit>
    void ForEachLooseNear(glm::vec3 position, float distance, const Visit& visit) const;

    /**
     * \brief Calls a function for the particles of the objects whose path is near a position. Some are further than
     *  asked, and one may be given once for each of its points.
     * \tparam Visit A callable that takes the index of a particle.
     * \param position The position to look around.
     * \param distance How far to look: the radius of a particle and one of the two reaches at the most.
     * \param visit Gets each particle, by its index.
     */
    template<std::invocable<uint32_t> Visit>
    void ForEachGroupedNear(glm::vec3 position, float distance, const Visit& visit) const;

    /**
     * \brief Calls a function for the places where a particle may be when something stops it at any moment of the step.
     * \tparam Visit A callable that takes a position.
     * \param index The index of the particle.
     * \param visit Gets each place.
     */
    template<std::invocable<glm::vec3> Visit>
    void ForEachStoppedPlace(uint32_t index, const Visit& visit) const;

private:
    // The points of the particles without a group, or of the ones of the objects.
    struct PointSet {
        std::vector<uint32_t> Points{};

        SpatialHash Hash{};
    };

    void _findCommonMotion(const CandidateParticles& candidates);

    // Returns how far from the nearest point a point of a path can be.
    float _samplePaths(const CandidateParticles& candidates);

    template<std::invocable<uint32_t> Visit>
    void _forEachNear(const PointSet& set, glm::vec3 position, float distance, const Visit& visit) const;

    // Of all the particles, and which of them each is of.
    std::vector<glm::vec3> _points{};

    std::vector<uint32_t> _owners{};

    // Where the points of each particle begin, and one more.
    std::vector<uint32_t> _firstPoints{};

    PointSet _loose{};

    PointSet _grouped{};

    // What most of the particles do in the step, and in how many points a stopped one goes back by it.
    glm::vec3 _commonMotion{};

    uint32_t _commonPointCount{};

    float _straightReach{};

    float _stoppedReach{};

    // Scratch memory of _findCommonMotion().
    std::vector<glm::vec3> _sortedMotions{};
};

template<std::invocable<uint32_t> Visit>
void ParticlePaths::ForEachLooseNear(const glm::vec3 position, const float distance, const Visit& visit) const {
    _forEachNear(_loose, position, distance, visit);
}

template<std::invocable<uint32_t> Visit>
void ParticlePaths::ForEachGroupedNear(const glm::vec3 position, const float distance, const Visit& visit) const {
    _forEachNear(_grouped, position, distance, visit);
}

template<std::invocable<glm::vec3> Visit>
void ParticlePaths::ForEachStoppedPlace(const uint32_t index, const Visit& visit) const {
    // On its path until it is stopped, going back by what most do after.
    const auto points{GetPoints(index)};
    for (auto point{0uz}; point < points.size(); ++point) {
        visit(points[point]);
        const auto along{(static_cast<float>(point) + 0.5f) / static_cast<float>(points.size())};
        for (uint32_t commonPoint{0}; commonPoint < _commonPointCount; ++commonPoint) {
            const auto back{(static_cast<float>(commonPoint) + 0.5f) / static_cast<float>(_commonPointCount)};
            if (along + back <= 1.f + 0.5f / static_cast<float>(points.size()) + 0.5f / static_cast<float>(_commonPointCount)) {
                visit(points[point] - _commonMotion * back);
            }
        }
    }
}

template<std::invocable<uint32_t> Visit>
void ParticlePaths::_forEachNear(const PointSet& set, const glm::vec3 position, const float distance, const Visit& visit) const {
    // With one point each, a point has the index of its particle: its owner is not read.
    const auto hasSeveralPoints{HasSeveralPoints()};
    set.Hash.ForEachNear(position, distance, [&](const uint32_t point) { visit(hasSeveralPoints ? _owners[point] : point); });
}
