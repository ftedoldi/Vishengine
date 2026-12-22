#include "DebugPassSystem.h"

#include "Components/BoundingBox.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/CoordinateUtils.h"
#include "Coordinates/Transform.h"
#include "DataStructures/Frustum.h"
#include "Platform/Gpu/Framebuffer.h"
#include "RenderingComponents/RenderPasses.h"
#include "Resources/DebugLines.h"
#include "Resources/FrameTime.h"
#include "Resources/ParticleLines.h"

#include <optional>
#include <vector>

DebugPassSystem::DebugPassSystem(GpuDevice& device, const RenderShaders& shaders)
    : _lineDrawer{device, shaders.Lines}, _particleLineDrawer{device, shaders.ParticleLines} {}

void DebugPassSystem::Update(entt::registry& registry, const RenderContext& context) const {
    RenderPasses::ForEach(registry, context, RenderLayer::DebugFrustumIntersections, [&](entt::entity, const RenderTarget& target, const Transform& viewTransform, const glm::mat4& projectionMatrix) {
        const auto cullingFrustum{RenderPasses::GetCullingFrustum(registry, target)};
        auto insideBatch{_lineDrawer.BeginBatch(viewTransform, projectionMatrix, {1.f, 0.f, 0.f})};
        auto outsideBatch{_lineDrawer.BeginBatch(viewTransform, projectionMatrix, {0.f, 1.f, 0.f})};
        registry.view<const BoundingBox, const WorldTransform>().each([&](const BoundingBox& boundingBox, const WorldTransform& worldTransform) {
            const auto worldBox{CoordUtils::TransformBox(boundingBox.Box, worldTransform.Value)};
            auto& batch{FrustumUtils::IntersectsFrustum(worldBox, cullingFrustum) ? insideBatch : outsideBatch};
            batch.AddBox(worldBox.Min, worldBox.Max);
        });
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
