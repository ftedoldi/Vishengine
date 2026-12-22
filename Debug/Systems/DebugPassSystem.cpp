#include "DebugPassSystem.h"

#include "Debug/Draw/DebugLines.h"
#include "Debug/Draw/ParticleLines.h"
#include "Debug/Rendering/CullingOverlayConstants.h"
#include "Debug/Rendering/DebugPasses.h"
#include "Platform/Gpu/Framebuffer.h"
#include "RenderingComponents/CullingCounts.h"
#include "RenderingComponents/RenderPasses.h"
#include "Resources/FrameTime.h"

#include <optional>
#include <vector>

DebugPassSystem::DebugPassSystem(GpuDevice& device, const RenderShaders& shaders)
    : _lineDrawer{device, shaders.Lines}, _particleLineDrawer{device, shaders.ParticleLines}, _cullingOverlay{device, shaders} {}

void DebugPassSystem::Update(entt::registry& registry, RenderContext& context) {
    RenderPasses::ForEach(registry, context, RenderLayer::DebugFrustumIntersections, [&](const entt::entity targetEntity, const RenderTarget& target, const Transform& viewTransform, const glm::mat4& projectionMatrix) {
        _drawCullingOverlay(registry, context, targetEntity, target, viewTransform, projectionMatrix);
    });

    auto* const debugLines{registry.ctx().find<DebugLines>()};
    const auto* const particleLines{registry.ctx().find<const ParticleLines>()};
    const auto hasLines{debugLines && !debugLines->Lines.empty()};
    const auto hasParticleLines{particleLines && (particleLines->ParticleCount > 0 || particleLines->ConstraintCount > 0)};
    if (!hasLines && !hasParticleLines) {
        return;
    }
    RenderPasses::ForEach(registry, context, RenderLayer::DebugLines, [&](entt::entity, const RenderTarget&, const Transform& viewTransform, const glm::mat4& projectionMatrix) {
        if (hasLines) {
            // A draw call for each run of lines with the same color.
            std::optional<LineBatch> batch{};
            glm::vec3 batchColor{};
            for (const auto& line : debugLines->Lines) {
                if (!batch || line.Color != batchColor) {
                    batch.reset();
                    batch.emplace(_lineDrawer.BeginBatch(viewTransform, projectionMatrix, line.Color));
                    batchColor = line.Color;
                }
                batch->AddLine(line.Start, line.End);
            }
        }
        if (hasParticleLines) {
            _particleLineDrawer.Draw(*particleLines, viewTransform, projectionMatrix);
        }
    });
    if (!debugLines) {
        return;
    }

    // After drawing them: every line is seen, however short it lasts.
    const auto* const frameTime{registry.ctx().find<const FrameTime>()};
    const float deltaSeconds{frameTime ? frameTime->DeltaSeconds : 0.f};
    std::erase_if(debugLines->Lines, [deltaSeconds](DebugLines::Line& line) {
        line.RemainingSeconds -= deltaSeconds;
        return line.RemainingSeconds <= 0.f;
    });
}

void DebugPassSystem::_drawCullingOverlay(entt::registry& registry, RenderContext& context, const entt::entity targetEntity, const RenderTarget& target,
                                          const Transform& viewTransform, const glm::mat4& projectionMatrix) {
    // Not null: ForEach draws only on the targets that have one.
    const auto& framebuffer{*context.Framebuffers.Get(target.Output)};
    context.Camera.Set(viewTransform, projectionMatrix);
    _cullingOverlay.BeginMask(framebuffer.GetSize());
    // The ones that the shown frustum keeps, then every mesh that the target shows: at the same depth the first stays.
    const auto keptView{context.Scene.AcquireView()};
    context.Scene.Cull(keptView, VE::DebugPasses::GetShownCullingFrustum(registry, targetEntity, target), RenderLayer::DebugFrustumIntersections, context.Shaders.Culling);
    context.Scene.BindForDrawing(keptView);
    _cullingOverlay.AddToMask(context, VE::Culling::KeptColor);
    RenderPasses::CullAndBind(registry, context, target, RenderLayer::DebugFrustumIntersections);
    _cullingOverlay.AddToMask(context, VE::Culling::CulledColor);
    _cullingOverlay.Draw(framebuffer);
    registry.ctx().emplace<CullingCounts>() = context.Scene.ReadCullingCounts(keptView);
}
