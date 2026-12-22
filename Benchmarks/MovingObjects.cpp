// How long a frame of the engine takes with many objects that move at every frame, as they will with the physics.
// Run it in Release, with the numbers of objects to try: VishengineBenchmarks 10000 50000 100000 (the default).
// For each number: nothing moves, a tenth of the objects sway, all of them sway, all of them fall (they go from a cell of the
// octree to another more often). The times are medians, in milliseconds.

#include "AssetStores/Handle.h"
#include "AssetStores/MaterialAsset.h"
#include "AssetStores/MeshShapes.h"
#include "Camera/CameraFactory.h"
#include "Components/Camera/ActiveCameraTag.h"
#include "Coordinates/Transform.h"
#include "Core/App/Engine.h"
#include "Core/Factories/MeshNodeFactory.h"
#include "Core/Factories/RenderTargetFactory.h"
#include "Core/TransformUtils.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Profiler.h"
#include "Resources/DisplaySettings.h"
#include "Resources/ViewportSizes.h"

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <flat_map>
#include <string>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

constexpr int WarmUpFrames{30};

constexpr int MeasuredFrames{200};

// The steps of the frame that are shown: their names in the Profiler, and in the table.
struct Step {
    const char* ProfilerName{};
    const char* Column{};
};

constexpr std::array Steps{Step{"Transform", "Transform"}, Step{"Spatial", "Spatial"}, Step{"GPU scene update", "GpuScene"},
                           Step{"Shadow pass (CPU)", "Shadows"}, Step{"Scene pass (CPU)", "ScenePass"}, Step{"Renderer (GPU)", "GPU"}};

double MillisecondsSince(const Clock::time_point start) { return std::chrono::duration<double, std::milli>(Clock::now() - start).count(); }

double Median(std::vector<double> values) {
    if (values.empty()) {
        return 0.;
    }
    const auto middle{values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2)};
    std::ranges::nth_element(values, middle);
    return *middle;
}

enum class Motion {
    // Back and forth by 30 cm, around where they were made.
    Sway,
    // Down by 20 cm at every frame, back up every 50 frames.
    Fall,
};

// A wall of cubes in front of the camera, all in view, with the default lights.
class MovingObjects {
public:
    explicit MovingObjects(const std::size_t objectCount) {
        auto& registry{_engine.GetRegistry()};
        // The default scene is small; it brings the lights, with the shadows.
        _engine.LoadScene({});

        const auto side{static_cast<std::size_t>(std::ceil(std::sqrt(static_cast<double>(objectCount))))};
        constexpr float spacing{1.5f};
        const auto width{static_cast<float>(side) * spacing};
        // Far enough to see the whole wall with a vertical field of view of 60 degrees; above the floor of the default scene.
        const auto distance{width / (2.f * std::tan(glm::radians(30.f))) * 1.1f};
        const glm::vec3 center{0.f, width / 2.f, -distance};

        const auto camera{CameraFactory::CreateGameCamera(registry, glm::vec3{0.f, center.y, 0.f}, {.FovDegrees = 60.f, .NearPlaneZDistance = 0.1f, .FarPlaneZDistance = distance * 2.f}, 1.f)};
        registry.emplace<ActiveCameraTag>(camera);
        RenderTargetFactory::CreateView(registry, camera, _engine.GetMainFramebuffer());

        const auto start{Clock::now()};
        auto& assets{_engine.GetAssets()};
        const auto cube{assets.Meshes.Add(MeshShapes::MakeBox(glm::vec3{0.5f}))};
        std::vector<Handle<MaterialAsset>> materials{};
        for (int i{0}; i < 8; ++i) {
            const auto shade{static_cast<float>(i) / 8.f};
            materials.push_back(assets.Materials.Add({.ColorDiffuse = {1.f - shade, 0.3f, shade, 1.f}}));
        }
        for (auto i{0uz}; i < objectCount; ++i) {
            const auto column{i % side};
            const auto row{i / side};
            const auto position{center + glm::vec3{static_cast<float>(column) - static_cast<float>(side) / 2.f,
                                                   static_cast<float>(row) - static_cast<float>(side) / 2.f, 0.f} * spacing};
            const auto entity{registry.create()};
            TransformUtils::AddTransform(registry, entity, Transform{position});
            const std::array part{MeshNodeFactory::MeshPart{cube, materials[i % materials.size()]}};
            MeshNodeFactory::AddMeshes(registry, entity, assets.Meshes, part);
            _objects.push_back(entity);
            const auto index{static_cast<std::size_t>(entt::to_entity(entity))};
            if (index >= _positions.size()) {
                _positions.resize(index + 1);
            }
            _positions[index] = position;
        }
        // Until the first frame is over: the objects are added to the systems there.
        _runFrame();
        _spawnMilliseconds = MillisecondsSince(start);

        // As fast as possible, not at the pace of the screen: the engine applies it at the end of the next frame.
        _engine.GetRegistry().ctx().get<DisplaySettings>().VSync = false;
    }

    [[nodiscard]] double GetSpawnMilliseconds() const { return _spawnMilliseconds; }

    // Every stride-th object moves at every frame (0: none of them).
    void Measure(const char* const name, const Motion motion, const std::size_t stride) {
        _moving.clear();
        for (auto i{0uz}; stride > 0 && i < _objects.size(); i += stride) {
            _moving.push_back(_objects[i]);
        }
        for (int frame{0}; frame < WarmUpFrames; ++frame) {
            _move(motion);
            _runFrame();
        }

        std::vector<double> frames{};
        std::vector<double> moves{};
        std::flat_map<std::string, std::vector<double>> steps{};
        for (int frame{0}; frame < MeasuredFrames; ++frame) {
            const auto start{Clock::now()};
            _move(motion);
            moves.push_back(MillisecondsSince(start));
            _runFrame();
            frames.push_back(MillisecondsSince(start));
            for (const auto& entry : Profiler::GetEntries()) {
                steps[entry.Name].push_back(entry.LastMilliseconds);
            }
        }

        std::printf("  %-12s %8.2f %8.2f", name, Median(frames), Median(moves));
        for (const auto& step : Steps) {
            std::printf(" %10.2f", Median(steps[step.ProfilerName]));
        }
        std::printf("\n");
        std::fflush(stdout);
    }

private:
    // As a physics step would: a new pose for each moving object.
    void _move(const Motion motion) {
        if (_moving.empty()) {
            return;
        }
        ++_time;
        // Computed once: a sine for each object would take longer than writing its pose.
        std::array<float, 64> offsets{};
        for (auto phase{0uz}; phase < offsets.size(); ++phase) {
            offsets[phase] = 0.3f * std::sin(0.1f * static_cast<float>(_time) + static_cast<float>(phase));
        }
        const auto fall{-0.2f * static_cast<float>(_time % 50)};
        TransformUtils::SetRelativeTransforms(_engine.GetRegistry(), _moving, [&](const entt::entity entity) {
            const auto index{static_cast<std::size_t>(entt::to_entity(entity))};
            const auto offset{motion == Motion::Sway ? glm::vec3{0.f, 0.f, offsets[index % offsets.size()]} : glm::vec3{0.f, fall, 0.f}};
            return Transform{_positions[index] + offset};
        });
    }

    // The frame of Game.
    void _runFrame() {
        glfwPollEvents();
        _engine.BeginFrame();
        const auto& window{_engine.GetWindow()};
        _engine.GetRegistry().ctx().get<ViewportSizes>().Sizes[_engine.GetMainFramebuffer()] = {window.GetWidth(), window.GetHeight()};
        _engine.Simulate();
        _engine.Render();
        if (const auto* const windowImage{_engine.GetSwapchain().GetImage()}) {
            _engine.GetFramebuffers().Get(_engine.GetMainFramebuffer())->PresentToWindow(*windowImage);
        }
        _engine.EndFrame();
    }

    Engine _engine{};

    std::vector<entt::entity> _objects{};

    // The objects that move in the current measure.
    std::vector<entt::entity> _moving{};

    // Where the objects are at rest, by entity index.
    std::vector<glm::vec3> _positions{};

    int _time{0};

    double _spawnMilliseconds{};
};

}

int main(const int argc, char** argv) {
    std::vector<std::size_t> objectCounts{};
    for (int i{1}; i < argc; ++i) {
        objectCounts.push_back(std::strtoull(argv[i], nullptr, 10));
    }
    if (objectCounts.empty()) {
        objectCounts = {10'000, 50'000, 100'000};
    }

    for (const auto objectCount : objectCounts) {
        MovingObjects benchmark{objectCount};
        std::printf("%zu objects (made and added in %.0f ms)\n", objectCount, benchmark.GetSpawnMilliseconds());
        std::printf("  %-12s %8s %8s", "", "frame", "move");
        for (const auto& step : Steps) {
            std::printf(" %10s", step.Column);
        }
        std::printf("\n");
        benchmark.Measure("still", Motion::Sway, 0);
        benchmark.Measure("10% sway", Motion::Sway, 10);
        benchmark.Measure("all sway", Motion::Sway, 1);
        benchmark.Measure("all fall", Motion::Fall, 1);
    }
    return 0;
}
