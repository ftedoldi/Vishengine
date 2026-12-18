#include "MeshPicker.h"

#include "DataStructures/Frustum.h"
#include "Platform/GpuCommands.h"
#include "Platform/GpuDevice.h"
#include "Platform/RenderFormats.h"
#include "Shaders/GlslShaders/Bindings.h"

#include <glm/gtc/matrix_transform.hpp>

#include <array>
#include <cassert>
#include <span>

MeshPicker::MeshPicker(GpuDevice& device)
    : _identifierImage{device, {.Width = 1, .Height = 1, .Format = VE::RenderFormats::Identifier, .MipLevels = 1,
                                .Usage = GpuImageUsage::Sampled | GpuImageUsage::ColorAttachment}},
      _depthImage{device, {.Width = 1, .Height = 1, .Format = VE::RenderFormats::Depth, .MipLevels = 1,
                           .Usage = GpuImageUsage::Sampled | GpuImageUsage::DepthAttachment}} {}

std::optional<RaycastHit> MeshPicker::Pick(RenderContext& context, const PickRequest& request) const {
    const auto& [viewTransform, projectionMatrix, position, viewportSize]{request};

    // Moves the pixel to the center of the view, and scales it up to the whole view.
    const auto pixelMatrix{glm::scale(glm::mat4{1.f}, glm::vec3{viewportSize, 1.f}) * glm::translate(glm::mat4{1.f}, glm::vec3{-position, 0.f})};
    const auto pixelProjectionMatrix{pixelMatrix * projectionMatrix};
    auto& scene{context.Scene};
    const auto view{scene.AcquireView()};
    scene.Cull(view, FrustumUtils::FromMatrix(pixelProjectionMatrix * viewTransform.ToMatrix()), context.Shaders.Culling);

    auto& commands{context.Device.GetCommands()};
    const std::array colors{&_identifierImage};
    commands.SetRenderTarget(colors, &_depthImage);
    commands.SetViewport(0, 0, 1, 1);
    // 0 means nothing.
    commands.ClearRenderTarget({.Color = VkClearColorValue{.uint32 = {0, 0, 0, 0}}, .Depth = 1.f});

    commands.Use(context.Shaders.Picking);
    context.Camera.Set(viewTransform, pixelProjectionMatrix);
    scene.BindForDrawing(view);
    for (const auto& batch : scene.GetBatches()) {
        // Not null: GpuScene makes no batch for a material that has been released.
        const auto* const material{context.Assets.Materials.Get(batch.Material)};
        assert(material);
        if (const auto* const textureDiffuse{context.Assets.Textures.Get(material->TextureDiffuse)}) {
            textureDiffuse->Bind(commands, VE::Bindings::TextureDiffuseBinding);
        }
        scene.DrawCommands(batch.FirstCommand, batch.CommandCount, material->IsTwoSided);
    }

    uint32_t identifier{};
    commands.ReadImage(_identifierImage, 0, 0, 1, 1, std::as_writable_bytes(std::span{&identifier, 1}));
    if (identifier == 0) {
        return std::nullopt;
    }

    float depth{};
    commands.ReadImage(_depthImage, 0, 0, 1, 1, std::as_writable_bytes(std::span{&depth, 1}));
    const auto viewPosition{glm::inverse(projectionMatrix) * glm::vec4{position, depth, 1.f}};
    const glm::vec3 point{viewTransform.Invert().TransformPosition(glm::vec3{viewPosition} / viewPosition.w)};
    return RaycastHit{scene.GetInstanceEntity(identifier - 1), glm::length(glm::vec3{viewPosition} / viewPosition.w), point};
}
