// The number of each buffer and texture that a shader reads, written once: the shaders #include it, and C++ reads it as VE::Bindings.
// const and guards, because GLSL has neither constexpr nor pragma once. See "Phase 0.4" in Docs/Vulkan.md.
#ifndef VE_BINDINGS_H
#define VE_BINDINGS_H

#ifdef __cplusplus
namespace VE::Bindings {
#endif

// Each kind of resource has the numbers from its first one to the first one of the next kind, and the storage buffers start at 0. The
// one layout of the pipelines is made from these.
const int FirstUniformBinding = 10;
const int FirstSamplerBinding = 14;
// The samplers of depths, which compare (sampler2DShadow).
const int FirstDepthSamplerBinding = 16;
const int BindingCount = 17;

// Storage buffers of the particle shaders (Particle*.glsl).
const int ParticlePositionBinding = 0;
const int ParticleVelocityBinding = 1;
const int ParticleCorrectionBinding = 2;
const int ParticleConstraintBinding = 3;
const int ParticleFixedMoveBinding = 4;
const int ParticleColliderBinding = 5;
const int ParticleLinkBinding = 6;
const int ParticleHeadBinding = 7;
// The trees of the meshes in ParticleColliders.glsl.
const int ParticleMeshNodeBinding = 8;
const int ParticleMeshVertexBinding = 9;
// Of the contact shaders, which have no constraints and no fixed particles to move.
const int ParticleMovedBinding = ParticleConstraintBinding;
const int ParticleContactPositionBinding = ParticleFixedMoveBinding;
// In the shader of the regions, the same.
const int ParticleRegionBinding = ParticleConstraintBinding;

// Storage buffers of the shader that draws the particles as lines (ParticleLinesVertex.glsl).
const int ParticleLinePositionBinding = 0;
const int ParticleLinePreviousPositionBinding = 1;
const int ParticleLineRadiusBinding = 2;
const int ParticleLineConstraintBinding = 3;

// Storage buffers of the shader that writes the vertices of the cloths (ClothVertices.glsl).
const int ClothWriterPositionBinding = 0;
const int ClothWriterPreviousPositionBinding = 1;
const int ClothWriterClothBinding = 2;
const int ClothWriterVertexBinding = 3;
const int ClothWriterNormalBinding = 4;
const int ClothWriterBoundsBinding = 5;

// Storage buffers of the scene (SceneInstances.glsl, SceneMaterials.glsl, CullInstances.glsl).
const int SceneInstanceBinding = 0;
const int SceneVisibleInstanceBinding = 1;
const int SceneDrawableInfoBinding = 2;
const int SceneCommandBinding = 3;
const int SceneMaterialBinding = 4;

// Uniform blocks. The push constants of a pipeline have no number: they are not in the list.
const int StepBinding = 10;
const int CameraBinding = 11;
const int LightsBinding = 12;

// Samplers: the texture unit that each is bound to.
const int TextureDiffuseBinding = 14;
const int TextureSpecularBinding = 15;
const int ShadowMapBinding = 16;

#ifdef __cplusplus
}
#endif

#endif
