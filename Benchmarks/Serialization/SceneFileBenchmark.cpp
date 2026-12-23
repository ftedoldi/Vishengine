// How long a scene takes to become the text of its file, and to come back from it.
// Run it in Release, with the numbers of entities to try: VishengineSceneBenchmarks 1000 10000 100000 (the default).
// Each entity has a name and a transform, one in ten has nine children, one in ten is a sphere that stops the particles. The
// times are medians, in milliseconds. The disk is not measured.

#include "Components/Name.h"
#include "Coordinates/Transform.h"
#include "Core/Factories/PhysicsFactory.h"
#include "Core/Reflection/EngineReflection.h"
#include "Core/Serialization/SceneReader.h"
#include "Core/Serialization/SceneWriter.h"
#include "Core/TransformUtils.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

constexpr int Repetitions{7};

// Of work that tells whether it succeeded.
template<std::predicate Work>
double MeasureMilliseconds(const Work& work) {
    std::array<double, Repetitions> times{};
    for (auto& time : times) {
        const auto start{Clock::now()};
        const bool isDone{work()};
        time = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        if (!isDone) {
            std::printf("It failed: the times mean nothing\n");
        }
    }
    std::ranges::sort(times);
    return times[Repetitions / 2];
}

void FillScene(entt::registry& registry, const std::size_t count) {
    auto parent{entt::entity{entt::null}};
    for (auto i{0uz}; i < count; ++i) {
        const auto entity{registry.create()};
        const bool isRoot{i % 10 == 0};
        registry.emplace<Name>(entity, std::format("Entity number {}", i));
        // Numbers with many digits, as the ones of a model.
        const auto place{static_cast<float>(i)};
        TransformUtils::AddTransform(registry, entity, Transform{glm::vec3{place * 0.137f, 1.f / (place + 1.f), -place * 0.719f}}, isRoot ? entt::entity{entt::null} : parent);
        if (isRoot) {
            parent = entity;
        }
        if (i % 10 == 5) {
            PhysicsFactory::AddSphereCollider(registry, entity, {.Radius = 0.3f});
        }
    }
}

void Measure(const std::size_t count) {
    entt::registry scene{};
    FillScene(scene, count);
    const auto text{VE::Serialization::WriteScene(scene)};
    if (!text) {
        std::printf("%s\n", text.error().c_str());
        return;
    }
    const auto writing{MeasureMilliseconds([&scene] { return VE::Serialization::WriteScene(scene).has_value(); })};
    const auto reading{MeasureMilliseconds([&text] {
        entt::registry loaded{};
        return VE::Serialization::ReadScene(loaded, *text).has_value();
    })};
    std::printf("%10zu %12.2f %12.2f %12.2f\n", count, static_cast<double>(text->size()) / 1.e6, writing, reading);
}

}

int main(const int argc, char** argv) {
    VE::Reflection::RegisterEngineComponents();
    std::vector<std::size_t> counts{};
    for (int i{1}; i < argc; ++i) {
        counts.push_back(std::strtoull(argv[i], nullptr, 10));
    }
    if (counts.empty()) {
        counts = {1000, 10000, 100000};
    }
    std::printf("%10s %12s %12s %12s\n", "Entities", "Text (MB)", "Write (ms)", "Read (ms)");
    std::ranges::for_each(counts, Measure);
    return EXIT_SUCCESS;
}
