#include "RenderingComponents.h"

#include <utility>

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
