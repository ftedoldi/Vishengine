# Vulkan port

The port from OpenGL 4.6 to Vulkan 1.3 is done step by step, as a study path. Each step leaves a short section here: what was
done and why. The engine draws and simulates with Vulkan since phase 3; OpenGL is gone from the project.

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
  shadow map in `SceneFragment.glsl` (only x and y are scaled to 0..1). The ray of `PickRequestSystem` does not depend on it.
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
  `CameraBinding`, `TextureDiffuseBinding`, ...). A shader does `#include "Bindings.h"` (glslc finds it with `-I`) and
  writes `layout (std430, binding = ParticlePositionBinding)`; C++ includes the same file and reads `VE::Bindings::ParticlePositionBinding`.
  The file is valid in both languages: `const int`, because GLSL has no `constexpr`; `#ifndef` guards, because GLSL has no
  `#pragma once` and a program includes it from several files; `#ifdef __cplusplus` around the namespace. The constants that were
  in `GpuParticleShaders.h`, `CameraBuffer.cpp`, `ClothVertexWriter.cpp`, `GpuScene.cpp`, `ParticleLineDrawer.cpp`,
  `ScenePassSystem.cpp`, `MeshPicker.cpp` and `PushConstants.h` are gone. A constant expression in `layout (binding = ...)` needs
  GLSL 4.40 or later; glslc compiles every program when the engine is built, so a shader that breaks it shows at once.
- Not in the file: the places of the vertex attributes of the meshes (`MeshStore.cpp`, `SceneVertex.glsl`), which are not resources.
- The two `samplerBuffer` of the trees of the meshes are storage buffers now (`GpuColliders.cpp`): the buffers were already there,
  only their view as a texture is gone. Vulkan has texel buffers, but they need a buffer view and another type of descriptor.
  The cost is that the contact shaders use ten storage buffers; OpenGL guarantees 8, and that was the reason for the textures. The
  limit of this GPU was not queried; desktop Vulkan devices report far more (from memory).
- `screenTexture` had binding 17, which no C++ code bound a texture to. Its shaders went with phase 3, and the number with the review
  (see "Review"): the samplers are 14 to 16.
- Tests: it was `ProgramNumbers.EveryResourceHasItsOwnNumber`, which asked OpenGL for the blocks and samplers of every program. Since phase 3
  there is no program to ask: `Tests/Unit/ShaderSourceTests.cpp` reads the shaders as text and checks that every number is a constant of
  `Bindings.h`, that a stage does not use one twice, and that each kind has the numbers of its range.
- The validator step: glslc compiles every stage in the build (phase 3), which is the validation; `glslangValidator` was not needed.

## Phase 0.5: the reads of the GPU in one place

- In OpenGL the CPU reads a buffer or a texture where it is (`glGetNamedBufferSubData`, `glGetTextureImage`) and the driver waits for
  the GPU by itself. In Vulkan (from memory of the specification) a buffer in the memory of the GPU cannot be read by the CPU: after a
  barrier the GPU copies it (`vkCmdCopyBuffer`) into a buffer in memory that the CPU can map, and the CPU waits for a fence before it
  looks at that memory. A texture is copied to such a buffer too. Reading is then a request that takes some time.
- Every read of the engine goes through `GpuReadback` (`Platform/GpuReadback.h`), so that the Vulkan version is one class. Two kinds:
  - A read that waits: `GpuReadback::ReadBuffer(buffer, firstElement, span)` and `ReadTexel<T>(texture, format)`. For what is not asked
    every frame. The barrier that the shaders' writes need is inside (it was in `GpuScene::ReadVisibleEntities` only).
  - A read that does not wait: `Request(buffer, offset, bytes)`, then `IsReady()` in a later frame, then `Take(span)`. It owns the copy
    buffer and the fence. The copy is of the buffer as it was at the `Request` (a test checks it), as the copy command of Vulkan is.
- The places, with what each was:

  | Where | Used by | Waits? |
  |---|---|---|
  | `GpuParticleBuffers.cpp:152,163` `ReadPositions`, `ReadPreviousPositions` (when stale) | `Translate`, which `PhysicsSystem.cpp:306` calls when the origin moves; tests | yes |
  | `GpuParticleBuffers.cpp:174,184` `ReadVelocities`, `ReadLinks` | tests, `ReadSearchedParticleCount` | yes |
  | `MeshStore.cpp:97-100` `Read` (its `Download` helper is gone) | tests | yes |
  | `GpuScene.cpp:274-275` `ReadVisibleEntities` | tests | yes |
  | `MeshPicker.cpp:63,68` `Pick` (the texel of the identifier and of the depth) | `MeshPickSystem`, on a click | yes |
  | `ClothVertexWriter.cpp:82-95` the boxes of the cloths | `ClothMeshSystem` every frame | no: `Request`, `IsReady`, `Take` |

- Not through it: `GpuTimer` (query results, which Vulkan reads from a query pool in its own way) and the reads of the tests, which
  still call OpenGL directly (they change with the tests, phase 7).
- What the plan had wrong: it listed the reads of positions, velocities and links as made "when an object moves between solvers". No
  such code exists yet; `ReadPositions` and `ReadPreviousPositions` run in the engine only for the move of the origin.
- The picker waits, and in Vulkan it will wait for a whole frame to be submitted. A click can wait for a frame or two, so it can become
  a read that does not wait: `MeshPickSystem.cpp` already works as a request and a result (`MeshPicking` in `registry.ctx()`), so it would
  keep the read pending and set the result in a later frame. Not done: the picker draws into one framebuffer, which must not be drawn
  into again before the texels are taken.
- Tests: `GpuReadbackTest` (`Tests/OpenGL/GpuReadbackTests.cpp`): buffers, from an element on, what a shader wrote with no barrier of the
  caller (on this driver it also works without one; the test is for the day it does not), the request and the take, the snapshot, the
  two texel formats. The reads that moved are covered by the tests that already used them (picking in `RenderPipelineTests`, the boxes in
  `ClothVertexWriterTests`, the rest in the solver, scene and model tests).

## Phase 0b: the Vulkan sandbox

- `Sandbox/Vulkan` (target `VulkanSandbox`) is a program outside the engine, to write Vulkan from the start. It is built when the
  Vulkan SDK is found: `VULKAN_SDK`, `VISHENGINE_VULKAN_SDK`, or an unpacked SDK in `build/toolchain/VulkanSDK`.
- Session 1, `Context`: instance (with the validation layer and a debug messenger), surface, physical device, device, queue.
  OpenGL does all of it inside the context that GLFW makes (`Core/Window.cpp`): the driver chooses the GPU, makes the one queue
  and switches on every feature of 4.6. In Vulkan each step is written, the features are asked for by name, and what was
  created is destroyed in the reverse order (the validation layer reports what is left).
- A function that returns a list is called twice (the count, then the list); a create info struct starts with `sType` and
  `pNext`, a chain of structs extends it (`VkPhysicalDeviceVulkan13Features` after `VkPhysicalDeviceFeatures2`).
- Run on the RTX 4050 Laptop: one GPU with six queue families. Family 0 has 16 queues for graphics, compute and transfer; family
  2 has 8 queues for compute and transfer only (what async compute will use, phase 9); families 1, 3, 4 and 5 are for transfer only.
- The loader warns that it found no layer manifest in the registry: expected with an SDK that is unpacked and not installed.
  `VK_ADD_LAYER_PATH`, set in `main.cpp`, is what makes it find the validation layer.
- Session 2, `Swapchain`: the images shown in the window, and a view of each. OpenGL has them in the default framebuffer of the
  window and resizes it by itself (`Core/Window.cpp:152`, `:194-203`); in Vulkan the program makes them (format, size, number,
  present mode) and makes them again when the window changes size. FIFO is `glfwSwapInterval(1)`; the format is UNORM because the
  engine does no gamma work; the images can be drawn on and copied to, for the blit of `Framebuffer::PresentToWindow`.
  Run: 3 images, resizes to the new size, a minimized window is skipped, no validation message.
- Session 3, `Pipeline` and `Renderer`: the triangle. A pipeline is the shaders and all the state of a draw as one object, made once
  (OpenGL sets that state with `glEnable` and the like before each draw, `Core/Window.cpp:105-109`). The shaders are GLSL compiled to
  SPIR-V by `glslc` at build time. The commands of a frame are recorded in a command buffer and then sent to the queue; the image goes
  through acquire, draw, present, ordered by two semaphores and a fence. The viewport has a negative height, so that y points up as in
  OpenGL, and the triangle has the same winding and culling as the engine's OpenGL.
- Session 4, two frames in flight: what the GPU uses while a frame runs (command buffer, "image ready" semaphore, "frame done"
  fence) is made twice, in the slots of `Renderer::Frame`. `Draw` waits only for the fence of its slot, so the CPU records one frame
  while the GPU runs the other. The "drawing done" semaphores stay one for each swapchain image, and the swapchain waits for the
  whole GPU when it is made again (rare). Deferred destruction of buffers is for phase 2.
- The sandbox follows `.claude/skills/cpp-modern-ecs`, since phases 1-4 are written from it: `Log` and `Paths` of the engine are
  compiled into it, helpers are functions, a constructor that throws ends the program.
- Session 5, compute: a compute shader (`Corners.comp`) writes the three corners of the triangle into a buffer, turning it with the time
  (a push constant), and the vertex shader of the draw reads them from the same buffer. New: `Buffer` (a buffer and its memory, two
  objects in Vulkan), `ComputePipeline`, push descriptors (`VK_KHR_push_descriptor`: the buffer is given in the command buffer as
  `glBindBufferBase` does), and two buffer barriers (compute write to vertex read; vertex read of the previous frame to compute write,
  as two frames are in flight). This is what `GpuParticleShaders.cpp:14-15` (`glDispatchCompute` and `glMemoryBarrier`) become.
- Synchronization validation is on (`VK_EXT_validation_features` in `Context.cpp`). It found two bugs of the earlier sessions:
  - The transition of the image to `PRESENT_SRC` had no destination stage, and the presentation was not ordered after it (`PRESENT_AFTER_WRITE`
    hazard). `dstStageMask = ALL_COMMANDS` fixes it; the stage of the semaphore signal can stay `ALL_GRAPHICS`.
  - A minimized window has a surface of 0x0 and no swapchain can have that size: `Swapchain::Recreate` leaves it as it is until the window is back.
- The layer did not report the buffer barriers when they were taken out (tried), maybe because the buffer comes through a push descriptor: it
  cannot be trusted for them, so they are written from the rules. Not verified further.
- The sandbox is done (phase 0b of the plan). A reading plan for it, from `main.cpp` down, is in `Docs/VulkanSandboxStudy.md`.
- Next: phase 1, the core in the engine (`GpuDevice`); and the validator step of 0.4.

## Phase 1: the device, the commands, the buffers

- `Platform/Gpu/GpuDevice`: the instance, the device, the queue, the memory allocator (VMA, `Libs/VulkanMemoryAllocator`) and a
  timeline semaphore that counts the submissions. Each submission has a serial; the GPU says which it has finished. An object that the GPU may
  still use is retired with the serial of the commands recorded so far (`Retire`), and destroyed when the GPU has passed it. `BeginFrame` waits for
  the frame that came two before; `EndFrame` submits.
- `Platform/Gpu/GpuCommands`: what is asked of the GPU, recorded as it is asked, in the command buffer of the device. It has the state that
  OpenGL had in the context: the buffers at the numbers of `Bindings.h` (one push descriptor set, with all the bindings, that every
  pipeline has), the pipeline in use, the push constants (real ones, 128 bytes), and they stay when a command buffer ends. A binding stays when
  its buffer gets new storage (`GpuBuffer::Reallocate`), as in OpenGL; one that is destroyed is bound to zeros.
- Barriers are made as they are needed, for buffers: something wrote (a copy, an update, a dispatch) and nothing has said so yet, or a
  draw read and a write follows. One memory barrier names the stages and the accesses of buffers (not all commands). `Read` waits.
- Staging memory: chunks of 16 MB that the CPU writes, kept while a submission reads them, reused after. Small updates go inside the command buffer.
- `Platform/Gpu/GpuBuffer` (as `GlBuffer`), `Platform/Gpu/GpuPipeline` (compute for now, as `Shader`): the pipelines have one layout.
- Tests: `Tests/Support/GpuTest` gives every test one `GpuDevice` without a window and fails the test if the validation layer says anything.
  The executable is `VishengineGpuTests` (`Tests/Gpu/`), with shaders in `Tests/Shaders/` that glslc compiles when it is built.
- The validation layer is used in a debug build unless `VISHENGINE_VULKAN_VALIDATION` is 0, and in a release build only when it is 1 (it slows
  the CPU a lot, and who runs a release is not who checks it). The test programs set it to 1 when it is not set.

## Phase 2: images, render targets, draws, the swapchain

- `Platform/Gpu/GpuImage` (a 2D image and its view, as a texture or a renderbuffer), `GpuSampler` (the settings of a sampler: the device keeps one
  for each, `GpuDevice::GetSampler`), `GpuPipeline::Graphics` (vertex and fragment SPIR-V, the layout of the vertices, the formats of the
  images drawn on), `GpuSwapchain` (the images of a window; `GetImage()` takes the one of the frame, `Present()` sends the frame and shows it).
- `GpuCommands` keeps the render target as `glBindFramebuffer` did: `SetRenderTarget`, `SetViewport`, `ClearRenderTarget`, `SetCullBackFaces`,
  `Draw`, `DrawIndexedIndirect`. The scope of a render target (`vkCmdBeginRendering`) is begun by the first draw and ended by anything that cannot
  be inside it: a copy, a dispatch, a barrier, another target. The images that were drawn on are then in the layout for the shaders, so
  sampling one needs nothing. Layouts are known by the commands, by the handle of the image, and change when they must.
- A draw has the y up of OpenGL: the viewport has a negative height, so what is drawn is stored from the top row, and the textures that are
  read in the shaders from a framebuffer, and the images shown by the editor, are not flipped (Phase 0.2).
- Dynamic state: viewport, scissor and the culling of back faces, so that one pipeline does for materials of one side and of two.
- A binding that has nothing (a sampler number before something is bound) holds a white texel or a far depth: a shader never reads a
  descriptor that does not exist.

## Phase 3: the engine draws and simulates with Vulkan

What changed, in the order the work was done (one commit, `Draw the engine with Vulkan`, because nothing runs half way):

- **Shaders.** The GLSL is for Vulkan only, with no `#ifdef`: `layout (location = N)` on every `in` and `out`, `gl_VertexIndex` and `gl_InstanceIndex`
  (which already include the base vertex and the base instance, so the extension of draw parameters is gone), the push constants are a
  `layout (std140, push_constant)` block, and the lookup of the shadow map turns y over (`projCoords.y = 1.0 - projCoords.y`) because the images are
  stored from their top row. The stages are compiled by `glslc --target-env=vulkan1.3` when the engine is built (the list is in the root
  `CMakeLists.txt`), into `<build>/Spirv/<name>.spv`, with a dependency file so that a change in an included file builds again what includes it. The
  executables have them next to them, in `Spirv/` (`Paths::GetSpirvDirectory()`); the GLSL is only in the source tree now.
  `ScreenVertexShader.glsl` and `ScreenFragmentShader.glsl` were used by nobody and went.
- **The window and the frame.** `Window` has no graphics API (`GLFW_NO_API`): no context, no `glfwSwapBuffers`. `Engine` has a `GpuDevice` made to present
  and a `GpuSwapchain`, declared after the window and before everything that uses the GPU. A frame is `device.BeginFrame()` (waits for the frame that used the
  slot two before, and frees what that one used) and `swapchain.Present()` (submits, shows). `Game` and the benchmarks copy the main framebuffer to the
  image of the window with a blit (`Framebuffer::PresentToWindow`); the editor draws its interface on that image.
- **Formats.** `RenderingComponents/RenderFormats.h`: the views are RGBA8 and D32 float (the 3 channels of RGB8 and the 24 bits of depth are not on every GPU, and a
  view is always sampled), what the picker writes is R32 uint. A framebuffer and the pipelines that draw on it share them.
- **The state machine.** Every class that called OpenGL (`GpuScene`, the passes, `LineDrawer`, `ParticleLineDrawer`, `MeshPicker`, `ClothVertexWriter`,
  the parts of `GpuParticleSolver`, `MeshStore`, `Texture`, `GpuTimer`) now records into `GpuCommands`: the same calls in the same order, with `GpuBuffer`
  for `GlBuffer`, `GpuPipeline` for `Shader`, `GpuImage` for the textures. The resources that name buffers (`ParticleLines`, `PhysicsEffectsState`) point at the
  `GpuBuffer` (the address does not change when it gets new storage, or when two are swapped). `GpuReadRequest` is the read that does not wait.
- **Vertex layouts.** A pipeline takes what its shader reads: `Meshes` (position, texture coordinates, normal), `PositionsAndTextureCoords` (the picker),
  `Positions` (the shadow pass and the debug lines), `None` (the lines of the particles find their ends from the number of the vertex). With more
  than the shader reads, the validation layer warns.
- **The editor.** `ImGuiVulkanBackend` starts the backend of ImGui for dynamic rendering (no render pass) and `ImageTextures` gives ImGui a descriptor set
  for each image it shows (retired when the image is made again). `GUIDrawer::Render` sets the image of the window as the target, clears it, and lets
  ImGui record into the scope that `GpuCommands::BeginRenderingForOthers()` has begun. The views are shown with uv from {0, 0} to {1, 1}: they are not flipped.
- **Removed.** `Libs/glad`, `GlBuffer`, `GlFence`, `Shader`, `ShaderUtils`, `GpuReadback` (the one of OpenGL), the OpenGL test fixture and the executable
  `VishengineOpenGLTests`, `ScreenVertexShader.glsl` and `ScreenFragmentShader.glsl`.

What the validation layer found while the engine ran, and was fixed:

- The first barrier of the image of the window had no source stage, and the submission waits for the image at the stages of a copy or of drawing: the layout
  change could come before the display let go. `VE::Gpu::ImageFirstUseStages` (`Platform/Gpu/GpuConstants.h`) names those stages, and a barrier from `UNDEFINED` starts there.
- A copy reads its source, and a write that comes after it (an update, a clear) must wait: a copy was not counted among the reads that a write waits for.
- `discard` becomes `OpDemoteToHelperInvocation`, which is a feature of the device (`shaderDemoteToHelperInvocation`): it is asked for and required.
- What the loader says (`Loader Message`) is about how Vulkan is installed, not about the engine: it is logged as information. An SDK that is only unpacked,
  as it is on this computer, says that it found no layer in the registry at every start.

Tests: `VishengineGpuTests` has everything that needed OpenGL (`Tests/Gpu/`, 564 tests, 563 pass); `VishengineUnitTests` (922) needs no GPU, and has
`ShaderSourceTests` now. The copy of the culling shader that accepts everything, which a test made at run time, is compiled by the build
(`Tests/MakeCullEverything.cmake`). `GpuTest` fails a test if the validation layer logged anything. What `ShaderTests` checked by asking OpenGL for
the offsets of the members of the blocks is not checked any more (the sizes of the blocks still have a `static_assert` in C++).

- The test that fails is `GpuPhysicsSystemTest.ARopeThatCollidesWithItselfDoesNotFallIntoItself` (0.7358 where it expects more than 0.8): it did the same, with
  OpenGL, on the commit before the port; the threshold was measured on another GPU.
- Not done: phase 9 (what Vulkan allows and OpenGL did not: asynchronous compute, the frames recorded on other threads).

## Review: what a second reading of the port changed

The port was read again, whole, on 2026-12-21, and every finding was fixed. Nothing was a bug that showed on this computer; the list is in the
order it was fixed, each with its reason. After it: 1008 unit tests and 580 GPU tests pass, and the rope test fails as it did.

What the validation layer sees, measured (SDK 1.4.370) by removing every buffer barrier on purpose and running the tests:

- It sees a hazard between two submissions on the queue, not only inside a command buffer.
- It sees buffers that a command names: a copy, an update, a fill, the vertices, the indices and the commands of an indirect draw.
- It is blind to buffers that shaders reach through push descriptors: fifty dispatches on one buffer with no barrier gave no message. On this
  GPU the result was wrong (6 where 50 was expected), so the tests that check results notice; the rule itself is checked by counting the
  barriers (`GpuCommands::GetStatistics`).

The fixes:

- **Hazards between frames.** `GpuCommands` forgot what read and wrote buffers at every new command buffer, so the first write of a frame had no
  barrier against the draws of the frame before, which the GPU may still be running (`BeginFrame` waits for the frame two before). Submission
  order alone orders nothing (the specification, from memory): only a barrier or a semaphore does. The two flags now stay across command buffers.
  `GpuDeviceTest.AWriteWaitsForWhatTheSubmissionBeforeReads` fails with a message of the layer without the fix.
- **`SetData` keeps the storage.** It made a new Vulkan buffer at every call, as `glNamedBufferData` gives new storage; the colliders, the
  solver, the cloths and the scene call it every step or frame. An update is ordered with the other commands, so only another size needs another
  storage (the size is what `.length()` gives a shader).
- **The application tests check validation.** `ApplicationTest::TearDown` did not call the one of `GpuTest`: the tests that run the real
  swapchain and the editor passed whatever the layer said.
- **The wait for the image of the window is the device's.** Only `Present()` gave the semaphore of the acquired image to a submission, so a
  wait for the GPU in the middle of a frame would have sent commands that write the image without waiting for the display. The swapchain now
  tells the device when it takes an image (`GpuDevice::WaitForImage`), and the next submission, whichever it is, waits.
- **Destructors do not throw.** `~GpuSwapchain` and `ImageTextures::Release` waited with `FlushAndWait`, which throws when a call fails: on a lost
  device the program ended before `main` logged the first error. `GpuDevice::WaitIdle()` is the same wait, which logs.
- **Staging memory is given back, and bounded.** `Platform/Gpu/GpuStagingMemory`: a chunk is freed when 120 submissions passed since it was used, and
  when the commands being recorded read more than 64 MB (`VE::Gpu::MaxPendingStagingBytes`) they are sent and waited for before more is
  allocated. Before, loading a scene left as much staging memory as everything it uploaded, for the life of the device. Not measured on a
  large scene.
- **The regions of the contacts are cleared on the GPU.** `Clear` with a pattern of two words built a vector on the CPU at every step of the
  physics (2 MB for 100,000 particles). It takes one word now (`vkCmdFillBuffer`), and the unmarked regions are a buffer that is copied.
- **Validation by build type.** On in a debug build unless `VISHENGINE_VULKAN_VALIDATION` is 0, off in a release one unless it is 1.
  `Platform/Environment` sets a variable on every platform (`_putenv_s` was Windows only).
- **One render scope for a target that is still bound.** The shadow map stays bound to its sampler number from the pass that reads it, and the
  next frame draws on it: every draw after the first ended the scope and began it again (measured by a test: 3 scopes for 3 draws). A number
  whose image is one of the target is left alone: a pipeline does not sample what it draws on.
- **Identity by number, not by handle.** A handle of Vulkan can come back after its object is destroyed. `GpuImage::GetId()` is a number that
  no other image of the device had (`GpuDevice::MakeId`), and `ImageTextures` keeps its descriptor sets by it, and frees the ones of the images
  that the frame before did not show. A destroyed pipeline tells the recorder (`Unbind`), as buffers and images did.
- **Checked at start.** The depth format must be drawn on and filtered (not every GPU must: from memory of the table of required formats); the
  window must take images that are drawn on and copied to; its format is chosen once (BGRA8 or RGBA8), because the pipeline of ImGui is made for
  it. `shaderDrawParameters` is not asked for: no shader uses it. A `GpuTimer` on a queue that writes no timestamps measures nothing, and says so.
- **One description of the binding table.** `Bindings.h` has the first number of each kind and the count (`FirstUniformBinding`,
  `FirstSamplerBinding`, `FirstDepthSamplerBinding`, `BindingCount`); `Platform/Gpu/GpuBindings.h` gives the kind of a number (`KindOf`), which the
  layout of the device, the recorder and the tests read. Binding 17 is gone. `Platform` no longer knows the shadow map: a number of a sampler of
  depths gets the depth placeholder.
- **`GpuCommands` is the recorder, and its parts are classes.** `GpuStagingMemory`, `GpuImageLayouts` (the layout of every image, and the
  barrier between two), `GpuPlaceholders` (what a number holds while nothing is bound), `GpuHostBuffer` (memory that the CPU reads, shared
  with `GpuReadRequest`). What the device and the objects of the GPU ask of the recorder was private and reached by friends: that was
  undone the same day, see "No class is a friend of another" below.
- **Vertex buffers are data.** A pipeline is given the attribute of each buffer of vertices (`GpuGraphicsState::VertexBuffers`); the meshes say
  theirs (`VE::Mesh::VertexFormats`). `Platform` knew the three buffers of `MeshStore`.
- **Only `Platform/` speaks Vulkan.** Above it the GPU is asked with the engine's types: `GpuFormat`, `GpuSampler`, `TextureFilter`,
  `TextureWrap`, `TextureBorder`, a `glm::vec4` to clear to. `AttachmentFormat` (whose `RGB8` and `Depth24Stencil8` were other names for RGBA8
  and D32) and `AttachmentStorage` (a renderbuffer was nothing) are gone. The files of the editor that feed the backend of ImGui are the border.
  `Architecture.OnlyThePlatformSpeaksVulkan` reads the sources for it.
- **A clear is one scope with its draws.** `ClearRenderTarget` began and ended a scope, and the first draw began another. The clear is kept and
  given to the scope that the next draw begins; it is done by itself only when the target changes, an image of it is used for something else,
  or the commands end.
- **The picker waits once.** It read the identifier and then the depth, each with a wait. `GpuCommands::CopyToHost` of an image copies without
  waiting: both texels, one wait.
- **The semaphores that presenting waits for are kept** when the swapchain is made again: showing an image may still be waiting for its own
  when the window changes size.
- **The warning about fields left out** (`-Wno-missing-field-initializers`) is off only for the files that fill Vulkan structs, not for the engine.

Decided, and why:

- A `const GpuBuffer` can be written through: `const` is about its storage (the handle and the size), as a `const GpuImage` can be drawn on. The
  systems draw from `const` functions, and what a buffer holds is the business of the commands.
- The sampler of the shadow map is apart from its image, so that the same image can be shown as a plain depth image, as the debug view does.

Tests that came with it: `GpuSwapchainTests` (frames, a wait in the middle of a frame, a new size, vsync, a frame without an image),
`ShaderBlockTests` (the offsets of the members of the blocks, read from the SPIR-V, which was the open item of phase 3), counts of barriers and
of render scopes, the staging memory, `Architecture.OnlyThePlatformSpeaksVulkan`.

Not done, on purpose: what phase 9 needs (a recorder for each queue or thread, a serial for each queue, hazards known buffer by buffer, shared
or transferred ownership between queue families). It is weeks of work and is only worth it with a measurement that asks for it.

## No class is a friend of another

The review had made private what the device and the objects of the GPU ask of the recorder (nine functions), and had made six classes
friends of `GpuCommands` to call them, so that a system could not end the command buffer by mistake. But a friend sees all of a class,
not nine functions, and what the classes asked of each other was hidden in a private part. It was replaced on 2026-12-21, and no friend
is left in the engine (`CodeStyle.NoClassIsAFriendOfAnother`):

- **The command buffer is the device's, from when it is begun to when it is used again.** The recorder began it and ended it, the device
  sent it and recycled it: one object with two owners, and that is what needed `_end()` and `_acquireCommandBuffer()`.
  `GpuDevice::GetCommandBuffer()` gives the one that the next `Submit()` sends, begun if it was not, and `Submit()` ends it. The recorder
  sees that it is another one because the serial changed (`GetCurrentSerial()`), and pushes its state again. Nothing on the recorder ends
  the command buffer, so there is nothing to hide.
- **What the objects ask of the recorder are commands.** `Unbind` (of a buffer, an image, a pipeline), `Rebind` (a buffer that got new
  storage), `Discard` (what an image holds is not needed), `PrepareToPresent`, `EndRendering`. They take the types of the engine, they
  mean something to anyone (OpenGL has them: `glBindBufferBase` with 0, `glInvalidateTexImage`), and none can break a frame: the worst
  that a wrong call does is what a wrong bind does. A buffer has an id (`GpuBuffer::GetId()`), as an image had, so that `Rebind` finds
  what is bound to it without its old handle.
- **The staging memory keeps its own books.** A chunk is marked with the serial of the commands being recorded when space is taken from
  it, so nobody tells it when they are sent. The device owns it and frees its idle chunks in `CollectGarbage()`; the recorder is given a
  reference to it when it is made.
- **`LineBatch` and `LogEntriesView`** have public constructors, and `LineDrawer::Draw` is public: it draws lines, which is no secret.

Not chosen: an abstract `GpuCommands` for the systems with the real class under it (thirty virtual functions, declared twice, for one
implementation), and public functions "for `Platform` only" that take Vulkan handles (how it was before the review: `End()` was there to
be called).

## Second review: the parts, the utilities, the documentation

The port was read again on 2026-12-22, for its structure: what is written twice, which classes do too much, what the comments say.
What was changed, and why:

**Latent defects.** None showed on this computer.

- **The staging memory is flushed.** Memory that the CPU writes may be of a kind (not `HOST_COHERENT`) whose writes the GPU sees only after
  `vmaFlushAllocation`, as the header of VMA says; nothing asked for the other kind, and only the side that reads had its call. The copy
  into the memory is now made by the class that owns it (`GpuStagingMemory::Write`), so that nobody can forget it. On memory that needs no
  flush the call does nothing.
- **`WaitIdle()` waits for the display too.** It waited for the timeline, which counts submissions, and `vkQueuePresentKHR` is not one: the
  swapchain and the semaphores that presenting waits for were destroyed after it. It now calls `vkDeviceWaitIdle` as well. That this covers
  presenting is what every program relies on, not what the specification promises (an extension, `VK_EXT_swapchain_maintenance1`, exists
  for it): from memory, not read again. The swapchain waits in the same way when it is made again.
- **A buffer that is bound before it has storage is bound to the storage it gets.** A binding kept no trace of a buffer without storage, so it
  went on holding the placeholder. It keeps the id of the buffer now, and `Rebind` finds it.
- **A view of `GpuScene` is bound until the next `Cull`.** The scene kept the address of the draw commands of the view, in a vector that grows
  when a view is added; and `Cull` binds the buffers of its own view, so drawing the one that was bound before would have drawn the wrong
  instances. The view is kept by its index, and `Cull` forgets it: an `assert` tells who draws without binding again.
- **No predicate does anything but answer.** Three calls of `std::erase_if` destroyed or retired what they were asked about.

**What the helper files are for.** The same few lines were written in many classes: two calls to fill a list, a create call with its check, a
handle with its destructor and its four other members, a barrier of twelve lines for one thing to say. Each is in one place now, and all of
them are functions or small types, not a layer: the code still calls Vulkan by name.

| File in `Platform/Gpu/` | What it holds |
|---|---|
| `VulkanHandles.h` | `Unique<Handle>`: a `std::unique_ptr` with a deleter that knows the instance or the device. |
| `VulkanMemory.h` | A buffer or an image with its memory (VMA), and the flush and invalidate of what the CPU reaches. |
| `VulkanCalls.h` | `Create` (a create call, its check, its owner) and `Enumerate` (the two calls of a list). |
| `VulkanBarriers.h` | The recording of one barrier, and the one after a copy that the CPU reads. |
| `VulkanTypes.h` | From the types of the engine to the ones of Vulkan: every `ToVulkan`, the aspect and the read layout of a format. |
| `../EnumFlags.h` | The operators of an enum whose values are bits. |

- **A handle has an owner, not a destructor.** `Unique` destroys, so a class that owns handles needs no destructor for them (rule of zero).
  What cannot be destroyed at once, because commands that are recorded may use it, is moved into `GpuDevice::KeepUntilDone`. The order in
  which the members are declared is the order in which they need each other, and so the opposite of the order in which they are destroyed.
- **A specialization of a variable template in a header is `inline`.** `IsFlags<GpuBufferUsage>` was `constexpr` alone, and each file that
  included it defined it again: the linker refused. The primary template needs nothing.

**Which class does what.** `GpuDevice` and `GpuCommands` were two classes of 25 and 30 members: every function could change every member, and
what a member meant depended on five others. They have the same public functions as before, and their members are parts, each with the state
that only it changes:

| Of `GpuDevice` | What it knows |
|---|---|
| `VulkanInstance` | The instance and the messages of the validation layer. |
| `ChosenGpu`, `MakeDevice` (`VulkanDevice.h`) | Which GPU can run the engine. One list of features says both what it must have and what the device is asked for. |
| `GpuBindingLayout` | The one layout of every pipeline, and the calls that need it: push descriptors and push constants. |
| `GpuSamplerCache` | One sampler for each description. |
| `GpuSubmissions` | The queue, the timeline, the command buffers: what a serial is, and when it is done. |
| `GpuRetirementQueue` | What is destroyed when a serial is done. |
| `GpuStagingMemory` | The memory that what is sent waits in. |

| Of `GpuCommands` | What it knows |
|---|---|
| `GpuShaderBindings` | What is bound at each number, and which numbers the command buffer lacks. |
| `GpuVertexBindings` | The buffers of vertices and indices. |
| `GpuPipelineState` | The two pipelines in use, and the push constants. |
| `GpuRenderTarget` | The images that are drawn on, the scope, the clear that waits for it. |
| `GpuRasterState` | The viewport and the culling. |
| `GpuBufferHazards` | What wrote and read buffers since the last barrier. |
| `GpuImageLayouts` | The layout of each image. |
| `GpuPlaceholders` | What the numbers hold while nothing is bound. |

- **The parts do not know each other**, and `GpuCommands` calls them in the order that Vulkan asks: `_prepareToDraw` is that order for a draw,
  from top to bottom. The three that hold what is bound have the same two functions, `Invalidate` (another command buffer: it has nothing)
  and `Push` (record what the next draw lacks).
- **The parts that decide without calling Vulkan have tests without a GPU** (`GpuRetirementQueue`).
- **`Submit` does not begin a command buffer to find that there is nothing to end.** `EndRendering` asks for it only when a scope is open or a
  clear waits.
- **A header includes what it needs, also of Vulkan.** Until 2026-12-22 the handles were declared by a file of their own (`VulkanForward.h`)
  and most headers only declared `GpuDevice`, so that who uses a buffer did not compile the headers of Vulkan. The declarations were everywhere
  and are gone: 115 of the 222 `.cpp` files compile those headers now, and 79 did before. Above `Platform/Gpu/` nobody names anything of Vulkan,
  as before (`Architecture.OnlyThePlatformSpeaksVulkan`). The parts are not hidden behind a pointer (pimpl): it would give an allocation and a
  second list of functions for nothing that anybody asked.

**What was written twice above `Platform/`.**

- **The size of a workgroup** was in eleven shaders and three `.cpp` files. It is in `ComputeGroups.h`, which GLSL and C++ include as they
  include `Bindings.h`, and `GpuCommands::DispatchFor(count)` does the division that rounds up. So are the other constants that both read
  (`SceneConstants.h`, and the ones of the particles): see `Common/CppWords.h`.
- **A buffer that grows** was written in four ways. `GpuBuffer::Reserve` (to twice the size at least, what it held is lost) and `GpuBuffer::Grow`
  (what it held is copied) are the two that are needed. The buffers of `MeshStore` stay the same objects when they grow, so what is bound to
  them stays bound: before, they were replaced by others.
- **The structs of the scene** were in two shaders each: `SceneData.glsl` and `DistanceConstraint.glsl` have them now.
- **One fragment shader for the lines** (`LineFragment.glsl`). There were two because the color was in the push constants, at another offset for
  each vertex shader (phase 0.3): the vertex shader gives it the color, `flat`.
- **The images of a scene without a shadow map.** `ScenePassSystem` had an image of one far texel of its own, as `GpuPlaceholders` has.
  `GpuCommands::UnbindTexture` asks for the second.
- **The loop over the batches** was in the scene pass and in the picker: `GpuScene::DrawBatches` has it, and calls back to bind the textures.
- **The names of the shaders** follow one rule, what it draws and then the stage: `SceneVertex`, `SceneFragment`, `ShadowVertex`,
  `EmptyFragment`, `PickingVertex`, `LineVertex`... All the pipelines that draw are made in `RenderShaders`, with the formats of what they draw on.
- **What nobody used is gone**: the filters and the wrapping of an attachment of `Framebuffer` (every sampler is asked by who samples), its
  viewport offset, its samplers.

**`GpuScene`** did four things in 27 members. It listens to the registry and culls and draws the views; the rest is in three classes, of which one
has tests without a GPU:

| Class | What it knows |
|---|---|
| `SceneInstances` | Which place each entity has in the buffer of the instances, and which places changed. |
| `SceneDrawables` | The different pairs of a mesh and a material, their IDs, how many instances each has. No GPU. |
| `SceneDrawList` | The commands and the batches made from them, with the bounds and the materials. |

**The physics on the GPU.** `GpuParticleSolver::Step` was 80 lines, and the bookkeeping of the CPU was mixed with the buffers, so none of it had a
test without a GPU. Now a step is `_beginStep`, `_runSubstep` for each substep, and the end; and five parts came out:

| Class or file | Taken from | Tests without a GPU |
|---|---|---|
| `CollidingObjects` | `GpuContacts`: how many objects collide and how, and the largest sizes. | `CollidingObjectsTests.cpp` |
| `GpuParticleMirror` | `GpuParticleBuffers`: what the CPU knows of the particles, and how it is packed for the shaders. | `GpuParticleMirrorTests.cpp` |
| `GpuFixedMoves` | `GpuParticleSolver`: the fixed particles on their way, their buffer and their shader. | |
| `GpuStepUniforms` | `GpuParticleSolver`: the block `Step`, made from the settings and the time. | |
| `GpuTriangleTrees` | `GpuColliders`: the trees of the meshes. | |

`Quaternion.glsl` has the function that turns a vector, which was in three shaders.

**What the comments say.** The headers of the port explained how each thing works, what OpenGL did in its place and who calls it. Who uses a
class needs what it does, what it asks, what it costs and what comes back: every public type and function of the headers says that in Doxygen
(`\brief`, `\tparam`, `\param`, `\return`), and the rest is here or with the bodies. The rule is in `.claude/skills/cpp-modern-ecs/SKILL.md`,
and `Tests/Unit/CodeStyleTests.cpp` checks what a test can: no plain comment in the public part of a header, no public function without its
block, no mention of OpenGL, no tag of more than two lines.

## Merged with the work of the other computer

`master` had moved on while the port was made: the files in folders by subject, the debug code apart from the game, the components
described at run time, the culling view in colors. The merge took the folders and the features of `master`, and the Vulkan of this branch.

- The shaders are in `Common/`, `Scene/`, `Debug/`, `Particles/` and `Screen/`, and include each other by relative path
  (`#include "../Common/Bindings.h"`). What `glslc` makes of them stays in one folder, so the C++ names a shader without its folder.
- The culling view was the only new code that spoke OpenGL. How it is drawn now is in `Docs/FrustumCullingView.md`.
- The paths in the sections above are the ones of their time.
