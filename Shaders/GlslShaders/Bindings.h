// The number of each buffer and texture that a shader reads, for the shaders and for the C++ code that binds them: one file, so
// that the two cannot differ. The shaders #include it (Shader.cpp expands that) and C++ reads it as VE::Bindings.
// OpenGL numbers the storage buffers, the uniform blocks and the texture units each from 0; a Vulkan pipeline has one list, so no
// number is used for two resources of one program. The kinds have ranges: storage buffers 0 to 9, uniform blocks 10 to 13, samplers
// 14 to 17. One number can be two buffers of two programs: only one program is in use at a time. See "Phase 0.4" in Docs/Vulkan.md.
// It is const and not constexpr, and it has guards and not pragma once, because GLSL has neither.
#ifndef VE_BINDINGS_H
#define VE_BINDINGS_H

#ifdef __cplusplus
namespace VE::Bindings {
#endif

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

// Uniform blocks. PushConstants is a block in OpenGL and push constants in Vulkan, which have no number.
const int StepBinding = 10;
const int CameraBinding = 11;
const int LightsBinding = 12;
const int PushConstantsBinding = 13;

// Samplers: the texture unit that each is bound to.
const int TextureDiffuseBinding = 14;
const int TextureSpecularBinding = 15;
const int ShadowMapBinding = 16;
const int ScreenTextureBinding = 17;

#ifdef __cplusplus
}
#endif

#endif
