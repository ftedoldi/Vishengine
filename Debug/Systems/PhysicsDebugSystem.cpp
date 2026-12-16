#include "PhysicsDebugSystem.h"

#include "Components/Physics/ParticleBody.h"
#include "Components/Physics/PlaneCollider.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Core/TransformUtils.h"
#include "Debug/Draw/DebugLines.h"
#include "Debug/Draw/DebugShowFlags.h"
#include "Debug/Draw/ParticleLines.h"
#include "Debug/Draw/PhysicsDraw.h"
#include "Resources/PhysicsState.h"

void PhysicsDebugSystem::Update(entt::registry& registry) {
    const auto* const showFlags{registry.ctx().find<const DebugShowFlags>()};
    const auto* const state{registry.ctx().find<const PhysicsState>()};
    const auto areShown{showFlags && showFlags->PhysicsLines && state != nullptr};
    if (auto* const particleLines{registry.ctx().find<ParticleLines>()}) {
        *particleLines = areShown ? VE::PhysicsDraw::MakeParticleLines(*state) : ParticleLines{};
    }
    auto* const debugLines{registry.ctx().find<DebugLines>()};
    if (!areShown || !debugLines) {
        return;
    }

    registry.view<const ParticleBody>().each([&](const ParticleBody& body) {
        // The ones of the GPU are drawn from its buffers: see ParticleLines.
        if (!body.IsOnGpu) {
            VE::PhysicsDraw::AddBody(*debugLines, *state, body);
        }
    });
    for (const auto plane : registry.view<const PlaneCollider, const RelativeTransform>()) {
        VE::PhysicsDraw::AddPlane(*debugLines, TransformUtils::ComputeWorldTransform(registry, plane));
    }
    for (const auto& solid : state->Solids) {
        VE::PhysicsDraw::AddSolid(*debugLines, solid, solid.Position + state->Origin);
    }
}
