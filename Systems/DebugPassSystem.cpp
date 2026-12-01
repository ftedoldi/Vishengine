#include "DebugPassSystem.h"

#include "Components/BoundingBox.h"
#include "Components/Camera/ViewFrustum.h"
#include "Components/DebugLine.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/CoordinateUtils.h"
#include "DataStructures/Frustum.h"
#include "Platform/Framebuffer.h"
#include "RenderingComponents/RenderPasses.h"

void DebugPassSystem::Update(entt::registry& registry, const RenderContext& context) const {
    RenderPasses::ForEach(registry, context, RenderLayer::DebugFrustumIntersections, [&](entt::entity, const RenderTarget& target, const RenderPass&, const Transform& viewTransform, const glm::mat4& projectionMatrix) {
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

    RenderPasses::ForEach(registry, context, RenderLayer::DebugLines, [&](entt::entity, const RenderTarget&, const RenderPass&, const Transform& viewTransform, const glm::mat4& projectionMatrix) {
        registry.view<const DebugLine>().each([&](const DebugLine& line) {
            _lineDrawer.BeginBatch(viewTransform, projectionMatrix, line.Color).AddLine(line.Start, line.End);
        });
    });
}
