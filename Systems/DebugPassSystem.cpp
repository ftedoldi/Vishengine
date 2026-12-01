#include "DebugPassSystem.h"

#include "Components/BoundingBox.h"
#include "Components/Camera/ViewFrustum.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/CoordinateUtils.h"
#include "DataStructures/Frustum.h"
#include "Platform/Framebuffer.h"
#include "RenderingComponents/RenderPasses.h"
#include "Resources/DebugLines.h"
#include "Resources/FrameTime.h"

#include <optional>
#include <vector>

void DebugPassSystem::Update(entt::registry& registry, const RenderContext& context) const {
    RenderPasses::ForEach(registry, context, RenderLayer::DebugFrustumIntersections, [&](entt::entity, const RenderTarget& target, const Transform& viewTransform, const glm::mat4& projectionMatrix) {
        const auto cullingViewpoint{registry.valid(target.CullingViewpoint) ? target.CullingViewpoint : target.Viewpoint};
        const auto* const viewFrustum{registry.try_get<const ViewFrustum>(cullingViewpoint)};
        if (!viewFrustum) {
            return;
        }
        auto insideBatch{_lineDrawer.BeginBatch(viewTransform, projectionMatrix, {1.f, 0.f, 0.f})};
        auto outsideBatch{_lineDrawer.BeginBatch(viewTransform, projectionMatrix, {0.f, 1.f, 0.f})};
        registry.view<const BoundingBox, const WorldTransform>().each([&](const BoundingBox& boundingBox, const WorldTransform& worldTransform) {
            const auto worldBox{CoordUtils::TransformBox(boundingBox.Box, worldTransform.Value)};
            auto& batch{FrustumUtils::IntersectsFrustum(worldBox, viewFrustum->Value) ? insideBatch : outsideBatch};
            batch.AddBox(worldBox.Min, worldBox.Max);
        });
    });

    auto* const debugLines{registry.ctx().find<DebugLines>()};
    if (!debugLines || debugLines->Lines.empty()) {
        return;
    }
    RenderPasses::ForEach(registry, context, RenderLayer::DebugLines, [&](entt::entity, const RenderTarget&, const Transform& viewTransform, const glm::mat4& projectionMatrix) {
        // A draw call for each run of lines with the same color.
        std::optional<LineDrawer::Batch> batch{};
        glm::vec3 batchColor{};
        for (const auto& line : debugLines->Lines) {
            if (!batch || line.Color != batchColor) {
                batch.reset();
                batch.emplace(_lineDrawer.BeginBatch(viewTransform, projectionMatrix, line.Color));
                batchColor = line.Color;
            }
            batch->AddLine(line.Start, line.End);
        }
    });

    // After drawing them: every line is seen, however short it lasts.
    const auto* const frameTime{registry.ctx().find<const FrameTime>()};
    const float deltaSeconds{frameTime ? frameTime->DeltaSeconds : 0.f};
    std::erase_if(debugLines->Lines, [deltaSeconds](DebugLines::Line& line) {
        line.RemainingSeconds -= deltaSeconds;
        return line.RemainingSeconds <= 0.f;
    });
}
