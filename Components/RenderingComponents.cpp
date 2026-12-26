#include "RenderingComponents.h"

#include <algorithm>
#include <array>
#include <utility>

namespace {

struct NamedLayer {
    std::string_view Name{};
    RenderLayer Layer{};
};

constexpr std::array NamedLayers{NamedLayer{"SceneMeshes", RenderLayer::SceneMeshes},
                                 NamedLayer{"ShadowCasters", RenderLayer::ShadowCasters},
                                 NamedLayer{"Culling", RenderLayer::Culling},
                                 // As it was called before: the models that were made then still have it.
                                 NamedLayer{"DebugFrustumIntersections", RenderLayer::Culling},
                                 NamedLayer{"DebugLines", RenderLayer::DebugLines},
                                 NamedLayer{"Sky", RenderLayer::Sky}};

}

std::optional<RenderLayer> FindRenderLayer(const std::string_view name) {
    const auto found{std::ranges::find(NamedLayers, name, &NamedLayer::Name)};
    return found != NamedLayers.end() ? std::optional{found->Layer} : std::nullopt;
}

RenderLayers RenderLayers::Of(const std::initializer_list<RenderLayer> layers) {
    RenderLayers result{};
    for (const auto layer : layers) {
        result.Add(layer);
    }
    return result;
}

#pragma region Layers

void RenderLayers::Add(const RenderLayer layer) {
    Bits.set(std::to_underlying(layer));
}

bool RenderLayers::Contains(const RenderLayer layer) const {
    return Bits.test(std::to_underlying(layer));
}

#pragma endregion
