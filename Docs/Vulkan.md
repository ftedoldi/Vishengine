# Vulkan port

The port from OpenGL 4.6 to Vulkan 1.3 is done step by step, as a study path. Each step leaves a short section here: what was
done and why.

## Phase 0.1: no OpenGL in the headers

- Only `.cpp` files and `Platform/` include `glad/gl.h`. The headers talk with `uint32_t` ids, `std::ptrdiff_t` sizes,
  `ShaderStage` and the classes of `Platform/` (`GlBuffer`, `GlFence`); a `static_assert` in each `.cpp` says that the OpenGL
  type is the one the header uses. Why: when the backend changes, only `.cpp` files change.
- What OpenGL hides and Vulkan asks for explicitly: the state of the context (in Vulkan, the pipeline), the order of the commands
  (barriers with stages and accesses), and the waits of the CPU for the GPU (fences and semaphores; `glGetNamedBufferSubData` and
  the display wait of `glfwSwapBuffers` stall without saying so).
- A GL buffer id is a name that the driver looks up; a `VkBuffer` is an opaque 64-bit handle with no memory until one is
  allocated and bound. The ids still cross the boundary as `uint32_t` (`ClothShapes`, `ParticleLines`): they become a type of
  ours in phase 2.
- To see when the code is written: the deferred destruction of resources, and what a `GpuFence` is.

## Phase 0.2: clip space depth from 0 to 1

- OpenGL has the depth of clip space from -1 to 1 by default; Vulkan from 0 to 1. `glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE)`
  makes OpenGL use the range of Vulkan, and `GLM_FORCE_DEPTH_ZERO_TO_ONE` makes the matrices of GLM do the same. What is written
  in the depth buffer does not change, only what the depth means in clip space (and the floats keep more precision).
- Where the engine assumed -1 to 1: the near plane of `FrustumUtils::FromMatrix` (the third row, not the sum of the third and
  the fourth), the position rebuilt from the depth in `MeshPicker` (`depth`, not `depth * 2 - 1`), and the coordinates of the
  shadow map in `fragment.glsl` (only x and y are scaled to 0..1). The ray of `PickRequestSystem` does not depend on it.
- The clip control is state of the context: the fixture of the tests sets it as `Window` does.
- Not done here: the y axis. In Vulkan clip space y points down, which a negative viewport height solves without touching the
  shaders (phase 3 and 4).
- Tried in the editor.

## Phase 0.3: the values of a dispatch as one struct

- Vulkan GLSL has no loose `uniform`. What changes from one dispatch to the next becomes one struct of at most 128 bytes
  (`VE::PushConstants::MaxBytes`, what every device accepts), a push constants block in Vulkan.
- `Shader::SetPushConstants<T>(const T&)` is the one function the code calls. In OpenGL it writes a small uniform buffer
  (made by the first call) and binds it to `VE::Bindings::PushConstantsBinding`; the shader declares
  `layout (std140, binding = PushConstantsBinding) uniform PushConstants { ... }`. In Vulkan the same call will record `vkCmdPushConstants`, and only the
  qualifier of the block changes. The members keep their names, so the body of the shader does not change.
- Temporary: one buffer written before each dispatch only works in OpenGL because the driver keeps the older value for the
  dispatches already queued (copies of the buffer, or a wait; not measured here). In Vulkan the dispatches would all read the last
  value. It is the simplest thing to write and to delete (phase 8). If it is measured slower than `glUniform1ui`, the inside of
  `SetPushConstants` changes to one buffer with a slot for each dispatch (`glBindBufferRange`), not its callers.
- The struct of the C++ side is defined next to its caller (`SolveConstants` in `GpuConstraints.cpp`), with a `static_assert` on
  its offsets. Where a number can fill the four bytes after a vec3, the struct is packed as std140 does (`CarryConstants`).
- A `bool` has no layout in a block for Vulkan: it is a `uint` (`IsMarking`), compared with 0 in the shader.
- Done: `ParticleConstraints`, `ParticleAnchors`, `ParticleCarry`, `ParticleRegions`, the two contact shaders (the block is in
  `ParticlePairs.glsl`), `ClothVertices`, `CullInstances`, and the two programs that draw lines (`LineDrawer`, `ParticleLineDrawer`).
- A block must be the same in every stage of a program, and Vulkan has one push constants block for a pipeline. So the vertex
  and the fragment shader of a program include the same file (`DebugLineConstants.glsl`, `ParticleLineConstants.glsl`), and the
  particle lines have a fragment shader of their own instead of sharing `debug_fragment.glsl`.
- The `Shader::SetUniform*` setters and the cache of locations are gone: nothing sets a loose uniform any more.
- With this, the only loose uniform left was the sampler `screenTexture` of `ScreenFragmentShader.glsl`, which had no binding
  (phase 0.4).

## Phase 0.4: one number for each resource of a program

- In OpenGL the uniform blocks, the storage blocks and the texture units are three lists, each numbered from 0, so one program can
  have a block `Step` at 0, a buffer `Positions` at 0 and a sampler at 0 (`ParticleStep.glsl`, `ParticleConstraints.glsl`,
  `ParticleColliders.glsl` before this step). A Vulkan descriptor set is one list: each resource of a pipeline has a number of its
  own, with one type (from memory of the specification, not re-read). A push descriptor set is one set, so the plan's "push descriptors
  with today's numbers" did not hold.
- The numbers now, the same in every program that has the resource:

  | Kind | Numbers |
  |---|---|
  | Storage buffers | 0 to 9 as they were; the trees of the meshes are 8 (`MeshNodes`) and 9 (`MeshVertices`) |
  | Uniform blocks | 10 `Step`, 11 `Camera`, 12 `Lights`, 13 `PushConstants` (not a descriptor in Vulkan, but a number of its own, so that a validator does not see a clash) |
  | Samplers | 14 `TextureDiffuse0`, 15 `TextureSpecular0`, 16 `ShadowMap`, 17 `screenTexture` |

  A number is not used for two kinds, so it is unique in every program. The same number can be two different buffers in two programs
  (0 is `Positions` in one and `InstanceBuffer` in another): only one program is bound at a time.
- The numbers are written once, in `Shaders/GlslShaders/Bindings.h`, with a name for each (`ParticlePositionBinding`,
  `CameraBinding`, `TextureDiffuseBinding`, ...). A shader does `#include "Bindings.h"` (expanded by `Shader.cpp` like any include) and
  writes `layout (std430, binding = ParticlePositionBinding)`; C++ includes the same file and reads `VE::Bindings::ParticlePositionBinding`.
  The file is valid in both languages: `const int`, because GLSL has no `constexpr`; `#ifndef` guards, because GLSL has no
  `#pragma once` and a program includes it from several files; `#ifdef __cplusplus` around the namespace. The constants that were
  in `GpuParticleShaders.h`, `CameraBuffer.cpp`, `ClothVertexWriter.cpp`, `GpuScene.cpp`, `ParticleLineDrawer.cpp`,
  `ScenePassSystem.cpp`, `MeshPicker.cpp` and `PushConstants.h` are gone. A constant expression in `layout (binding = ...)` needs
  GLSL 4.40 or later; the tests compile every program, so a driver that refuses it shows at once.
- Not in the file: the places of the vertex attributes of the meshes (`MeshStore.cpp`, `vertex.glsl`), which are not resources.
- The two `samplerBuffer` of the trees of the meshes are storage buffers now (`GpuColliders.cpp`): the buffers were already there,
  only their view as a texture is gone. Vulkan has texel buffers, but they need a buffer view and another type of descriptor.
  The cost is that the contact shaders use ten storage buffers; OpenGL guarantees 8, and that was the reason for the textures. The
  limit of this GPU was not queried; desktop Vulkan devices report far more (from memory).
- `screenTexture` has binding 17. No C++ code binds a texture to it: `ScreenVertexShader.glsl` and `ScreenFragmentShader.glsl` are
  only in the tests.
- Tests: `ProgramNumbers.EveryResourceHasItsOwnNumber` asks OpenGL for the blocks and samplers of every program and fails when two
  have the same number; `EngineShaders` checks the units of the samplers and the bindings of the blocks against the C++ constants.
- Not done yet: the build step with `glslangValidator`, and the explicit binding of anything else (nothing else is left without).
