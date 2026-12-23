# Port from OpenGL to Vulkan

Agreed with the user on 2026-12-10, in a session of its own ("conversione OpenGL a Vulkan"). The first two sections were
written from the short note that session left in memory; the section "Details" was then written by that session itself.

## The plan

- Target: Vulkan 1.3. Proposed libraries: VMA (memory) and volk (loader); push descriptors.
- **Phase 0, in OpenGL on `master`**, to make the port smaller:
  - GL types only in `Platform/`;
  - depth range 0..1;
  - uniforms gathered into structs the size of push constants;
  - GLSL that is valid for Vulkan, checked with glslang;
  - GPU read-backs behind one function.
- **Then a `vulkan` branch**, in this order: core, resources, pipelines, passes, GPU physics, editor, tests, removal of GL.
- The gains of Vulkan (async compute and the rest) only after it does everything OpenGL does now.

## How to work

The user wants to become skilled at Vulkan: the port is a study path done together, not a port done for them. Be the
teacher: explain each concept yourself, starting from the engine's current GL code, rather than sending them off to read.
The known sources (vkguide, Vulkan-Samples, the Khronos synchronization examples, the VMA docs) are what the explanations
rest on and are named, not homework. Let the user write the core pieces when they want to.

## Details

Written by the session "conversione OpenGL a Vulkan" on 2026-12-10, at commit `489eef9`. Nothing of it was started: no code
changed, no branch made. The figures below were measured then (by grep over the tracked sources); measure again before
relying on them.

### Why Vulkan, and what it will and will not give this engine

Vulkan does not make shaders faster: same GPU, same code. It removes driver work on the CPU and gives explicit control. For
Vishengine, which already renders GPU-driven (GPU culling, one `glMultiDrawElementsIndirect`), the CPU-overhead and
multithreaded-recording gains are small. What matters:

- **Async compute**: GPU physics on the compute queue, overlapping rendering. The main reason to do it.
- **Transfer queue**: loading big assets (e.g. `Venezia_Huge.glb`) without stalling the frame.
- **Subgroup operations everywhere**: faster prefix sums, reductions and sorts in the particle shaders (grid, cells, pairs).
- **No hidden waits**: today some read-backs stall the CPU without saying so (`glGetNamedBufferSubData`).
- **macOS through MoltenVK** (OpenGL there stops at 4.1, without compute: the engine does not run on a Mac today); mesh
  shaders and ray tracing, only if they become goals.
- Also: offline SPIR-V (same shader code on every vendor), much better validation (synchronization validation included).

The cost: the backend code grows 2-3 times, and synchronization bugs are the hard part.

### How much code it touches (measured 2026-12-10)

| What | Size |
|---|---|
| Sources outside `Libs/` | 346 files, ~41,600 lines |
| Non-test files calling OpenGL | ~25 files, ~3,500 lines; 355 calls to ~100 distinct GL functions |
| Tests in `Tests/OpenGL/` | ~8,500 lines, plus the fixture `Tests/Support/OpenGLTest.cpp` |
| GLSL shaders (`Shaders/GlslShaders/`) | 31 files, ~1,550 lines, `#version 460 core`, mostly std430 SSBOs |

The GL code sits in `Platform/`, `RenderingComponents/`, `Physics/Gpu/`, `Shaders/`, `AssetStores/` (Texture, MeshStore),
`Core/App/Window.cpp`, `Systems/Rendering/ScenePassSystem.cpp`, `Editor/GUIDrawer.cpp`. Components, ECS systems, CPU physics and data
structures do not change. GL types leak into headers: `Physics/Gpu/*.h` (`GpuParticleShaders.h` includes `<glad/gl.h>` and
has the `Send` template), `ClothVertexWriter.h`, `Shaders/Shader.h`.

Notes on the current code that the port must handle:
- ~20 loose uniforms (`FirstParticle`, `ParticleCount`, `Alpha`, `Translation`, `Rotation`, `Pivot`, ...) set by name.
- `ParticleColliders.glsl` uses two `samplerBuffer` (texture buffers).
- `PickingVertex.glsl` uses `GL_ARB_shader_draw_parameters`; base instance + `gl_InstanceID` becomes `gl_InstanceIndex`.
- `ParticleLinesVertex.glsl` uses `gl_VertexID` (becomes `gl_VertexIndex`).
- Read-backs: `GpuParticleBuffers.cpp` (positions, previous positions, velocities, links: when an object moves between
  solvers), `MeshStore.cpp`, `GpuScene.cpp` (commands and visible instances), `ClothVertexWriter.cpp` (bounds, already
  asynchronous with a fence), `MeshPicker.cpp` (`glReadPixels`).
- `ScenePanel` and `DebugFramebufferPanel` pass a GL texture id to `ImGui::Image` with flipped UVs.
- `DrawCommand` in `GpuScene.cpp` (20 bytes) already has the layout of `VkDrawIndexedIndirectCommand`.

### Decisions (recommended; confirm with the user when the work starts)

| Decision | Recommendation | Why |
|---|---|---|
| Version | Vulkan 1.3 + `VK_KHR_push_descriptor` | 1.3 has dynamic rendering (no render pass / framebuffer objects), synchronization2, timeline semaphores. Push descriptors map `glBindBufferBase(binding, buffer)` almost one to one. |
| Libraries | VMA (memory), volk (loader); vk-bootstrap optional | VMA is the de facto standard; the "no libraries" rule is for physics only. |
| Shaders | GLSL compiled to SPIR-V at build time with `glslangValidator` (Vulkan SDK) | Errors at build time; `#include` via `GL_GOOGLE_include_directive`. |
| Descriptors | Push descriptors with today's binding numbers | Smallest shader change. Bindless textures later (phase 9). |
| Backends | One backend at the end, no permanent abstraction over both | Keeping two doubles the work. |
| Where | Phase 0 on `master` (GL keeps working); the rest on a `vulkan` branch, rebased after each phase | |

### Phases

**Phase 0, in OpenGL, on `master` (4-6 days).** Each step leaves the engine working and is its own commit.
- 0.1 GL types only inside `Platform/` (and the `.cpp` files): out of `Physics/Gpu/*.h`, `ClothVertexWriter.h`, `Shader.h`.
- 0.2 Depth range 0..1: `glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE)` + `GLM_FORCE_DEPTH_ZERO_TO_ONE`. Y is handled later
  by a negative viewport height in Vulkan, with no shader change.
- 0.3 Loose uniforms gathered into one struct per shader, at most 128 bytes: the future push-constant block.
- 0.4 Vulkan-valid GLSL: `samplerBuffer` to SSBOs, every binding explicit, a build step running `glslangValidator -V` on all
  shaders while GL still compiles the sources.
- 0.5 GPU read-backs behind one function (synchronous, or "ready next frame"), the future staging + fence.

**Phase 0b, a sandbox outside the engine (3-5 days), for learning.** A separate CMake target in `Sandbox/Vulkan` (inside
the repo): (1) a triangle from scratch: instance, device, swapchain, pipeline, sync; (2) a compute shader writing a buffer
the triangle reads; (3) the same with 2 frames in flight and zero validation errors.

**Phase 1, the Vulkan core (8-10 days).** A `GpuDevice` resource: instance, validation layers + debug messenger in Debug,
physical device choice, queues (graphics, plus compute and transfer if separate), VMA. `Window`: GLFW with `GLFW_NO_API`,
surface, swapchain recreated on resize, vsync as present mode (replaces `glfwSwapInterval`). Frames in flight (2): command
pools and buffers, fences, semaphores. A staging ring buffer for uploads. Milestone: the window clears and presents with
zero validation errors, synchronization validation on.

**Phase 2, resources (4-6 days).** `GlBuffer` to `GpuBuffer` (`VkBuffer` + VMA allocation); `Texture` to `VkImage` with
mipmaps by blits; `Framebuffer` to render targets (images used with dynamic rendering, layout transitions; `FramebufferSpec`
stays); `MeshStore` to device-local vertex/index buffers uploaded through staging; `GpuTimer` to timestamp queries.

**Phase 3, shaders and pipelines (3-5 days).** `Shader` to `GraphicsPipeline` / `ComputePipeline` from SPIR-V; blending,
depth and culling (today scattered `glEnable`) become pipeline state. `SetUniform*` to `vkCmdPushConstants` with the
phase 0.3 structs. A pipeline cache on disk.

**Phase 4, render passes, in the order of `RenderPipeline::Update` (4-6 days).**
1. `GpuScene`: update, culling compute, barrier, `vkCmdDrawIndexedIndirect`.
2. `ShadowPassSystem`, then `ScenePassSystem`, with a barrier on the shadow map between them.
3. `DebugPassSystem`: `LineDrawer`, `ParticleLineDrawer`.
4. `MeshPickSystem`: copy the pixel to a staging buffer, read when the frame's fence is signalled.
5. `Framebuffer::PresentToWindow` to a blit onto the swapchain image.
The frame's command buffer reaches the systems through `RenderContext` (a resource), so systems still never call each other.
Milestone: the Player shows the same image as the GL version (compare screenshots of the same scene).

**Phase 5, GPU physics and cloth (4-6 days).** `GpuParticleSolver`, `GpuParticleBuffers`, `GpuColliders`,
`GpuConstraints`, `GpuContacts`, `ClothVertexWriter`. `Dispatch()` to `vkCmdDispatch` + a compute-to-compute barrier; each
`glMemoryBarrier` to a barrier naming the writing and reading stages. `Send()` (`glNamedBufferData` today) to the staging
ring. The `IsOnGpu` switch reads back synchronously (submit + wait on a fence): it is rare, fine. Milestone: the GPU
physics tests pass with today's tolerances.

**Phase 6, editor (2-3 days).** `imgui_impl_opengl3` to `imgui_impl_vulkan`; `ImGui::Image` gets a descriptor set
(`ImGui_ImplVulkan_AddTexture`); UVs back to `{0,0},{1,1}`.

**Phase 7, tests (4-6 days).** `Tests/Support/OpenGLTest.cpp` to a headless Vulkan fixture (device without swapchain);
`Tests/OpenGL/` to `Tests/Gpu/`, same assertions. Optional: Mesa lavapipe to run them without a GPU.

**Phase 8, remove GL and merge (1 day).** Remove `Libs/glad`, `OpenGL::GL`, `imgui_impl_opengl3` from `CMakeLists.txt`;
update the README; write `Docs/Vulkan.md`; update `claude-skills/` with the rules on GPU resources.

**Phase 9, the gains, only after parity, each measured before and after with `Benchmarks/`.** GPU physics on the compute
queue with timeline semaphores; asset loading on the transfer queue; subgroups in the particle shaders; bindless materials
and textures.

### Time

Without learning: ~30-40 working days for the port plus 4-6 for phase 0, about 7-9 weeks full time. As a study path
together: about 30-50% more, **10-12 weeks**. Synchronization (phases 1 and 5) is where the time goes.

### Risks

| Risk | Answer |
|---|---|
| Synchronization bugs, random glitches | Synchronization validation from phase 1; barriers always with exact stages and accesses, never "all to all" as a shortcut. |
| Flipped image, wrong depth | Solved before, in phase 0.2. |
| Struct layouts differ between C++ and GLSL | `static_assert` on sizes, as already done for `DrawCommand`. |
| The branch drifts from `master` | Phase 0 keeps the diff small; rebase after each phase. |

### How the sessions go

The user asked to be taught by Claude in sessions done together, not to be given reading. Each session has one topic that
fits in one sitting (e.g. "what a fence is and why 2 frames in flight", "the physics `glMemoryBarrier`s as Vulkan barriers"):
1. Start from the engine's GL code: what it does underneath and what the driver does without saying.
2. The same in Vulkan: what must be said explicitly, and why.
3. Write it: Claude while explaining, or the user with Claude following; when stuck, a hint before the solution.
4. Check it: validation layers and RenderDoc, explaining the errors.
5. Two lines in `Docs/Vulkan.md` on what was understood and why, so the next session starts from there.
Small commits; stop at each milestone; build and tests only when the user asks (so unbuilt work stays uncommitted).

Tools to install first: the Vulkan SDK (validation layers, glslang, vkconfig to turn on synchronization validation) and
RenderDoc.

**First session, proposed and not yet held: "how OpenGL hides the GPU from you".** Three places in the code:
`Core/App/Window.cpp` (the GL context, `glfwSwapBuffers` and what it hides), `Physics/Gpu/GpuParticleShaders.cpp`
(`glDispatchCompute` + `glMemoryBarrier`, the first contact with synchronization), `Physics/Gpu/GpuParticleBuffers.cpp`
(`glGetNamedBufferSubData`, a CPU wait nobody sees). From there to instance, device, queues and command buffers. Before
phase 0b it was also suggested to start with phase 0.1, which is useful even without Vulkan; the user had not chosen.

### Sources the explanations rest on (named, not homework)

| Topic | Sources |
|---|---|
| Overview | "Vulkan in 30 minutes" (Baldur Karlsson); Khronos Vulkan-Guide on GitHub |
| Instance, device, swapchain, frames in flight | vulkan-tutorial.com (first chapters); vkguide.dev (Vulkan 1.3, dynamic rendering) |
| Synchronization | "Yet another blog explaining Vulkan synchronization" (Hans-Kristian Arntzen); Khronos wiki "Synchronization Examples" |
| Memory | VMA documentation, "Recommended usage patterns"; NVIDIA "Vulkan dos and don'ts" |
| Pipelines, descriptors, push constants | vkguide chapters on descriptors and pipelines |
| Indirect draw, GPU culling, shadows | Sascha Willems samples: `indirectdraw`, `computecullandlod`, `shadowmapping` |
| Compute and barriers between dispatches | Sascha Willems samples: `computeparticles`, `computenbody` |
| ImGui | `example_glfw_vulkan` in `Libs/imgui` |
| Async compute, subgroups | GPUOpen (AMD) articles on async compute; "Vulkan Subgroup Tutorial" on the Khronos blog |

These were named from memory in that session, not read again then: check them before quoting them.
