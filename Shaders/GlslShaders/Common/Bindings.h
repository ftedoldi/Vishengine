#ifndef VE_BINDINGS_H
#define VE_BINDINGS_H

#ifdef __cplusplus

/**
 * \brief The number of each buffer and texture that a shader reads: the same constants for the shaders and for C++.
 *  See Docs/Rendering.md.
 */
namespace VE::Bindings {
#endif

/**
 * \brief The first number of the uniform blocks. The storage buffers have the numbers before it, from 0.
 */
const int FirstUniformBinding = 10;

/**
 * \brief The first number of the samplers of colors. The uniform blocks have the numbers before it.
 */
const int FirstSamplerBinding = 14;

/**
 * \brief The first number of the samplers of cube maps, which are read by direction. The samplers of colors have the numbers
 *  before it.
 */
const int FirstCubeSamplerBinding = 22;

/**
 * \brief The first number of the samplers of depths, which compare. The samplers of cube maps have the numbers before it.
 */
const int FirstDepthSamplerBinding = 24;

/**
 * \brief The first number of the images that a compute shader writes, one level at a time. The samplers of depths have the
 *  numbers before it.
 */
const int FirstStorageImageBinding = 28;

/**
 * \brief How many numbers there are. The images that are written have the last ones.
 */
const int BindingCount = 30;

/**
 * \brief The position and the inverse mass of each particle. From here on, the storage buffers of the shaders that
 *  move the particles.
 */
const int ParticlePositionBinding = 0;

/**
 * \brief The velocity and the radius of each particle.
 */
const int ParticleVelocityBinding = 1;

/**
 * \brief How much the constraints moved each particle in the current substep.
 */
const int ParticleCorrectionBinding = 2;

/**
 * \brief The distance constraints, sorted by color.
 */
const int ParticleConstraintBinding = 3;

/**
 * \brief Where the fixed particles that are moved in the step go from and to.
 */
const int ParticleFixedMoveBinding = 4;

/**
 * \brief The planes, then the solids.
 */
const int ParticleColliderBinding = 5;

/**
 * \brief The numbers that are kept for each particle to find what it touches.
 */
const int ParticleContactDataBinding = 6;

/**
 * \brief The first particle in each slot of the grid that the contacts are found in.
 */
const int ParticleHeadBinding = 7;

/**
 * \brief The nodes of the BVHs of the meshes that the particles collide with.
 */
const int ParticleBvhNodeBinding = 8;

/**
 * \brief The corners of the triangles of the meshes that the particles collide with.
 */
const int ParticleMeshVertexBinding = 9;

/**
 * \brief What the contacts leave of each particle for its velocity. It shares its number with the constraints, which
 *  the shaders of the contacts do not read.
 */
const int ParticleMovedBinding = ParticleConstraintBinding;

/**
 * \brief Where the contacts write the positions. It shares its number with the fixed moves, which the shaders of the
 *  contacts do not read.
 */
const int ParticleContactPositionBinding = ParticleFixedMoveBinding;

/**
 * \brief Which objects are in each region of space. It shares its number with the constraints, which the shader of the
 *  regions does not read.
 */
const int ParticleRegionBinding = ParticleConstraintBinding;

/**
 * \brief Where each particle is. From here on, the storage buffers of the shader that draws the particles as lines.
 */
const int ParticleLinePositionBinding = 0;

/**
 * \brief Where each particle was before the last step.
 */
const int ParticleLinePreviousPositionBinding = 1;

/**
 * \brief The radius of each particle, as the fourth number of its element.
 */
const int ParticleLineRadiusBinding = 2;

/**
 * \brief The distance constraints, each in its place.
 */
const int ParticleLineConstraintBinding = 3;

/**
 * \brief Where each particle is. From here on, the storage buffers of the shaders that write the vertices of the
 *  cloths and of the ropes.
 */
const int VertexWriterPositionBinding = 0;

/**
 * \brief Where each particle was before the last step.
 */
const int VertexWriterPreviousPositionBinding = 1;

/**
 * \brief Which particles and which vertices each object has.
 */
const int VertexWriterObjectBinding = 2;

/**
 * \brief The positions of the vertices of all the meshes, three numbers for each vertex.
 */
const int VertexWriterVertexBinding = 3;

/**
 * \brief The normals of the vertices of all the meshes, three numbers for each vertex.
 */
const int VertexWriterNormalBinding = 4;

/**
 * \brief The box that holds the vertices of each object, as the invocations look for it.
 */
const int VertexWriterBoundsBinding = 5;

/**
 * \brief The boxes of the meshes, where the ones of the objects go.
 */
const int VertexWriterMeshBoundsBinding = 6;

/**
 * \brief The instances of the drawables. From here on, the storage buffers of the scene.
 */
const int SceneInstanceBinding = 0;

/**
 * \brief Which instances of each drawable are drawn.
 */
const int SceneVisibleInstanceBinding = 1;

/**
 * \brief What is known of each drawable, which is a mesh with a material.
 */
const int SceneDrawableInfoBinding = 2;

/**
 * \brief The draw commands of the drawables.
 */
const int SceneCommandBinding = 3;

/**
 * \brief The materials of the drawables.
 */
const int SceneMaterialBinding = 4;

/**
 * \brief The boxes of the meshes.
 */
const int SceneMeshBoundsBinding = 5;

/**
 * \brief Which instances were visible in the last frame of a view.
 */
const int SceneVisibilityBinding = 6;

/**
 * \brief The draw commands of what only the late phase of the culling found.
 */
const int SceneLateCommandBinding = 7;

/**
 * \brief Which instances of each drawable they draw.
 */
const int SceneLateInstanceBinding = 8;

/**
 * \brief Where the instances that are no entities are. It shares its number with the visible instances, which the shader
 *  that writes them does not read.
 */
const int InstancePositionBinding = SceneVisibleInstanceBinding;

/**
 * \brief Where the instances that are no entities were before the last step. It shares its number with what is known of the
 *  drawables.
 */
const int InstancePreviousPositionBinding = SceneDrawableInfoBinding;

/**
 * \brief The coefficients of the ambient light that ProjectIrradiance.glsl finds.
 */
const int IrradianceCoefficientBinding = 0;

/**
 * \brief The values of a step of the physics. From here on, the uniform blocks. The push constants have no number.
 */
const int StepBinding = 10;

/**
 * \brief The fog of the scene: see Fog.glsl. It shares its number with the step of the particles, which no shader that draws reads.
 */
const int FogBinding = StepBinding;

/**
 * \brief The matrices of the camera that draws.
 */
const int CameraBinding = 11;

/**
 * \brief The lights of the scene, in the space of the view.
 */
const int LightsBinding = 12;

/**
 * \brief The coefficients of the ambient light: see Irradiance.glsl.
 */
const int IrradianceBinding = 13;

/**
 * \brief The colors of a material. From here on, the samplers.
 */
const int TextureDiffuseBinding = 14;

/**
 * \brief The specular colors of a material.
 */
const int TextureSpecularBinding = 15;

/**
 * \brief The image that a blur reads. It shares its number with the colors of a material, which the shaders of a whole
 *  image do not read.
 */
const int BlurImageBinding = TextureDiffuseBinding;

/**
 * \brief The color of the scene of a view, which the tone mapping reads. It shares its number with the colors of a material.
 */
const int SceneColorBinding = TextureDiffuseBinding;

/**
 * \brief The depths of the scene of a view. It shares its number with the colors of a material.
 */
const int ViewDepthBinding = TextureDiffuseBinding;

/**
 * \brief The depths that a level of a pyramid of DepthPyramids is made from. They share their number with the colors of a material.
 */
const int DepthPyramidSourceBinding = TextureDiffuseBinding;

/**
 * \brief A whole pyramid, which the culling reads. It shares its number with the colors of a material.
 */
const int DepthPyramidBinding = TextureDiffuseBinding;

/**
 * \brief The color of the blended surfaces of a view, added up. It shares its number with the colors of a material.
 */
const int AccumulatedColorBinding = TextureDiffuseBinding;

/**
 * \brief What that color is divided by. It shares its number with the specular colors of a material.
 */
const int AccumulatedWeightBinding = TextureSpecularBinding;

/**
 * \brief The colors of the meshes that the culling view shows. It shares its number with the colors of a material.
 */
const int CullingMaskBinding = TextureDiffuseBinding;

/**
 * \brief The same colors, blurred. It shares its number with the specular colors of a material.
 */
const int CullingHaloBinding = TextureSpecularBinding;

/**
 * \brief How much of the light is left on its way through the air. The tables of the atmosphere share their numbers with the
 *  textures of a material, and are read by the shaders of the sky.
 */
const int TransmittanceBinding = 14;

/**
 * \brief The light that was scattered more than once in the air.
 */
const int MultipleScatteringBinding = 15;

/**
 * \brief The light that comes from each direction of an atmosphere.
 */
const int SkyViewBinding = 16;

/**
 * \brief The light that comes from each direction: see Sky in Rendering/Sky.h. From here on, the cube maps.
 */
const int EnvironmentMapBinding = 22;

/**
 * \brief The depths of the scene as the light that casts the shadows sees them, around what is near the camera. The
 *  maps of what is further have the next numbers.
 */
const int ShadowMapBinding = 24;

/**
 * \brief The shadow map of the second part of the view.
 */
const int SecondShadowMapBinding = 25;

/**
 * \brief The shadow map of the third part of the view.
 */
const int ThirdShadowMapBinding = 26;

/**
 * \brief The shadow map of the last part of the view.
 */
const int FourthShadowMapBinding = 27;

/**
 * \brief The level of a pyramid of DepthPyramids that is made. From here on, the images that a compute shader writes.
 */
const int DepthPyramidLevelBinding = 28;

/**
 * \brief The environment map that is made. It shares its number with the levels of the pyramids.
 */
const int EnvironmentMapLevelBinding = DepthPyramidLevelBinding;

/**
 * \brief The table of the atmosphere that is made. It shares its number with the levels of the pyramids.
 */
const int SkyTableLevelBinding = DepthPyramidLevelBinding;

#ifdef __cplusplus
}
#endif

#endif
