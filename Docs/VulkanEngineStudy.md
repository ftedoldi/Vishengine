# Study plan: the engine on Vulkan

A reading path through what was done in the engine to go from OpenGL 4.6 to Vulkan 1.3 (`Docs/Vulkan.md`, phases 1 to 3), after the sandbox
(`Docs/VulkanSandboxStudy.md`, which comes first: the words and the objects are the same). Line numbers are the ones of commit `142e96b`: they move
when the code does, the function names do not.

How to work: about 6 sessions of 1.5 hours. Each step has what to read, what OpenGL did in its place (the old code is in `git show 489eef9:<path>`,
the last commit before the port), one thing to try, and questions to answer without looking. The engine is the same one, so the best way to see
a step is to run it:

    cmake --build build/debug --target Vishengine VishenginePlayer VishengineGpuTests
    build/debug/Vishengine/VishenginePlayer.exe        # the scene, without the editor
    build/debug/Vishengine/Vishengine.exe              # the editor
    build/debug/Tests/VishengineGpuTests.exe --gtest_filter=GpuDeviceTest.*

Every message that starts with `[error] Vulkan:` or `[warning] Vulkan:` comes from the validation layer. `[info] Vulkan loader: ...` is about
how Vulkan is installed on this computer (the SDK is only unpacked): it is expected.

## What the port is, in one picture

The engine did not change shape. It still has systems that draw and simulate by calling a state machine; the state machine now records Vulkan
commands instead of calling OpenGL.

| Was (OpenGL) | Is (Vulkan) | Where |
|---|---|---|
| the context of the window | `GpuDevice` (instance, device, queue, memory) and `GpuSwapchain` (the images of the window) | `Platform/GpuDevice.*`, `Platform/GpuSwapchain.*` |
| `glBindBufferBase`, `glUseProgram`, `glDispatchCompute`, `glDraw*` | `GpuCommands`: the same calls, recorded in a command buffer | `Platform/GpuCommands.*` |
| `GlBuffer` | `GpuBuffer` | `Platform/GpuBuffer.*` |
| a texture, a renderbuffer | `GpuImage` and a sampler of the device | `Platform/GpuImage.*`, `Platform/GpuSampler.h` |
| `Shader` (GLSL compiled at run time) | `GpuPipeline` (SPIR-V compiled when the engine is built) | `Platform/GpuPipeline.*`, root `CMakeLists.txt` |
| `GpuReadback` | `GpuCommands::Read`, `GpuReadRequest` | `Platform/GpuCommands.cpp`, `Platform/GpuReadRequest.*` |
| `glfwSwapBuffers`, `glfwSwapInterval` | `GpuSwapchain::Present`, `SetVSync` | `Platform/GpuSwapchain.cpp` |
| `imgui_impl_opengl3` | `imgui_impl_vulkan`, `ImGuiVulkanBackend`, `ImageTextures` | `Editor/` |

## Step 1. The frame, from `Engine` (40 minutes)

Read: the constructor (`Core/Engine.cpp:32`), `BeginFrame` (`:119`) and `EndFrame` (`:148`); then `Game::_tick` (`Core/Game.cpp`) and the order of the
members in `Core/Engine.h` (search `_device`).

What it shows: where the GPU enters the engine. The window has no graphics API; the device and the swapchain are members, made after the window and
destroyed before it. A frame starts with `device.BeginFrame()` and ends with `swapchain.Present()`, which submits what was recorded and shows the image.

OpenGL did instead: `Window` made the context (`git show 489eef9:Core/Window.cpp`) and `Engine::EndFrame` called `glfwSwapBuffers`.

Try: print the serial that `Present` submits (`GpuDevice::EndFrame`, `Platform/GpuDevice.cpp:508`) and look at how it grows by one a frame.

Check yourself: why is `_device` declared after `_window` and before `_assets`? What does `BeginFrame` wait for, and why does it not wait for the frame before?

## Step 2. `GpuDevice`: the device, the serials, the garbage (60 minutes)

Read: `CanRunTheEngine` (`Platform/GpuDevice.cpp:219`), the constructor (`:366`), `Submit` (`:426`), `FlushAndWait` (`:461`), `WaitFor` (`:484`),
`BeginFrame`/`EndFrame` (`:502`, `:508`), `Retire` and `CollectGarbage` (`:541`, `:545`).

What it shows: the engine refuses a GPU that lacks what it uses (Vulkan 1.3, dynamic rendering, synchronization2, timeline semaphores, demote to helper
invocation, 128 bytes of push constants, 10 storage buffers in a stage). Every submission has a number (the serial) that a timeline semaphore counts up to.
What the GPU may still use is not destroyed but retired with the serial of the commands recorded so far, and freed when the GPU has passed it: this one
mechanism replaces `glDeleteBuffers` (which the driver made safe by itself).

OpenGL did instead: the driver kept the objects alive while a command used them, and nothing in the engine knew.

Try: in `Tests/Gpu/GpuDeviceTests.cpp` read `ARetiredObjectIsDestroyedOnceTheGpuHasPassedIt` (`:57`) and break it: call `CollectGarbage()` before `FlushAndWait`
and see which of the two expectations notices.

Check yourself: what is a serial, and what is the difference between "submitted" and "complete"? Why can a read that waits (`FlushAndWait`) not be used every frame?

## Step 3. `GpuBuffer` and `GpuCommands`: updating and reading (60 minutes)

Read: `GpuBuffer::Reallocate` (`Platform/GpuBuffer.cpp:62`) and `_retire` (`:123`); in `GpuCommands.cpp`: `Update` (`:204`), `Read` (`:263`), `ReplaceBuffer` (`:570`),
and `_beforeAccess` (`:638`), the rule for the barriers of buffers.

What it shows: a buffer lives in memory that the CPU cannot touch. A small update is written into the command buffer; a larger one goes through a staging buffer
(memory the CPU writes) and a copy. A read does the same the other way and waits. `ReplaceBuffer` is why a buffer that gets new storage stays bound, as a GL
buffer did. `_beforeAccess` is the rule for barriers: something wrote and nothing has said so, or something read and a write follows: one memory barrier, with the
stages and accesses of buffers.

OpenGL did instead: `glNamedBufferSubData`, `glGetNamedBufferSubData` and `glMemoryBarrier` after the dispatches (`git show 489eef9:Physics/Gpu/GpuParticleShaders.cpp`).

Try: take `VK_PIPELINE_STAGE_2_TRANSFER_BIT` out of the stages of pending reads in `_beforeAccess` and run `GpuReadTest.ARequestHoldsWhatTheBufferHeldWhenItWasMade`: the layer
reports a write-after-read (it was a real bug, `Docs/Vulkan.md`, phase 3). Put it back.

Check yourself: why does `Update` choose between the command buffer and staging memory? What makes the barrier of the writes different from the one of the reads?

## Step 4. Pipelines, bindings and the way a dispatch runs (50 minutes)

Read: `GpuPipeline::Compute` and `Graphics` (`Platform/GpuPipeline.cpp:60`, `:74`), then `Use` (`GpuCommands.cpp:425`), `Dispatch` (`:429`), `_prepareToRun` (`:667`),
`_pushDescriptors` (`:680`). `Shaders/GlslShaders/Bindings.h`. One compute shader, `ParticleCarry.glsl`.

What it shows: every pipeline has the same layout (18 numbered resources and 128 bytes of push constants), so the table of what is bound lives in `GpuCommands` and is
pushed with the dispatch, like `glBindBufferBase` and the program state in the context. The number of each binding is written once, in `Bindings.h`, which the shaders
include and C++ reads.

OpenGL did instead: `Shader::UseProgram`, `Shader::SetPushConstants` (a small uniform buffer written before each dispatch) and `glBindBufferBase`.

Try: run `build/debug/Tests/VishengineUnitTests.exe --gtest_filter=*ShaderResources*` and then give two buffers of one shader the same number in `Bindings.h`: the test names which.

Check yourself: why is there one layout for every pipeline? What is a push constant, and where did the old code keep the same values?

## Step 5. Images, render targets, draws (60 minutes)

Read: `GpuImage` (`Platform/GpuImage.cpp`), `SetRenderTarget` (`GpuCommands.cpp:448`), `Draw` (`:488`), `DrawIndexedIndirect` (`:494`), `_prepareToDraw` (`:709`),
`_beginRendering` (`:769`), `_transitionImage` (`:835`) and `ScopeOf` (`:54`); then `Framebuffer::Bind` (`Platform/Framebuffer.cpp:70`).

What it shows: an image has a layout (how the GPU arranges its texels for a use), and the commands know it by the handle of the image and change it when the next use needs
another. A render target is a scope (`vkCmdBeginRendering`) that the first draw begins and anything that cannot be inside it ends (a copy, a dispatch, a barrier, another target);
the attachments are left in the layout for the shaders when it ends. The y of the scene is up, as it was: the viewport is drawn with a negative height, and images are stored from their top row.

OpenGL did instead: `glBindFramebuffer`, `glViewport`, `glClear`, and `glMultiDrawElementsIndirect` for what `DrawIndexedIndirect` does.

Try: in `ScenePassSystem::Update` (`Systems/ScenePassSystem.cpp:151`) comment out the `commands.Use(context.Shaders.Scene)`: the pipeline of the shadow pass is still bound, its formats are not the ones of the target, and the layer says so.

Check yourself: why is the render target scope not begun by `SetRenderTarget`? What does `ScopeOf` tell a barrier that the image is going to be used for?

## Step 6. The renderer: `GpuScene`, the passes, the picker (60 minutes)

Read: `GpuScene::Update` (`RenderingComponents/GpuScene.cpp:144`), `Cull` (`:168`), `BindForDrawing` (`:196`), `DrawCommands` (`:210`); `ScenePassSystem` (`Systems/ScenePassSystem.cpp:128`, `:151`);
`MeshPicker::Pick` (`RenderingComponents/MeshPicker.cpp`); `RenderShaders` (`RenderingComponents/RenderShaders.cpp`, which pipeline has which vertex layout and which formats).

What it shows: the renderer is the same code with other calls. The culling shader fills a buffer of draw commands, and the draws read it (`DrawIndexedIndirect`): the barrier between
the two is not written by the renderer, `GpuCommands` makes it. The picker draws one pixel and reads it back (`ReadImage`), which waits for the GPU.

OpenGL did instead: `glMemoryBarrier(GL_COMMAND_BARRIER_BIT | GL_SHADER_STORAGE_BARRIER_BIT)` after the cull, and `glReadPixels`-like reads in `MeshPicker` (`git show 489eef9:RenderingComponents/GpuScene.cpp`).

Try: run the player with `VISHENGINE_VULKAN_VALIDATION=0` and then with the layer on: the frame rate is the difference of the checks.

Check yourself: which stages does the barrier before an indirect draw have to cover? Why does the shadow pipeline have a layout with only the positions?

## Step 7. The physics and the cloths on the GPU (50 minutes)

Read: `GpuParticleSolver::Step` (`Physics/Gpu/GpuParticleSolver.cpp:126`) and `_dispatch` (`:351`); `GpuParticleBuffers::Grow` (`Physics/Gpu/GpuParticleBuffers.cpp`);
`ClothVertexWriter::Write` (`RenderingComponents/ClothVertexWriter.cpp`) and `GpuReadRequest` (`Platform/GpuReadRequest.cpp:30`, `:63`).

What it shows: dozens of dispatches in a row, one after the other, each seeing what the one before wrote: `GpuCommands` puts the barrier between them. A buffer that grows gets new storage in the same `GpuBuffer` object (`Grow` copies the old bytes into it): the addresses of the `GpuBuffer` objects are what other classes keep, not the handles. The bounds of the cloths come back a frame or two late through `GpuReadRequest`, which asks
without waiting: the CPU learns that the GPU is done by the serial.

OpenGL did instead: `glDispatchCompute` + `glMemoryBarrier` in `GpuParticleShaders::Dispatch`, and a fence in `GpuReadback`.

Try: run `build/debug/Tests/VishengineGpuTests.exe --gtest_filter=GpuParticleSolverTest.*`: each test makes the same objects in the solver of the GPU and in the one of the CPU, and compares them.

Check yourself: why does `ClothParticleBuffers` hold references to the buffers, and `ParticleLines` pointers? What would break if a `GpuBuffer` were moved to another address?

## Step 8. The editor: ImGui on Vulkan (40 minutes)

Read: `ImGuiVulkanBackend::Init` (`Editor/ImGuiVulkanBackend.cpp:22`), `ImageTextures::Get` (`Editor/ImageTextures.cpp:19`), `GUIDrawer::Render` (`Editor/GUIDrawer.cpp:80`),
`GpuCommands::BeginRenderingForOthers` (`Platform/GpuCommands.cpp`, search the name).

What it shows: the backend of ImGui is a library that records its own commands. It is given the command buffer inside a scope that `GpuCommands` has begun on the image of the window, and
`GpuCommands` forgets what it knew of the state afterwards. The images that the panels show are given to ImGui as descriptor sets, made once for each image and made again when the image is.

OpenGL did instead: `ImGui_ImplOpenGL3_RenderDrawData` and the texture name as the texture id.

Try: resize the editor window while it runs: the swapchain is made again (`GpuSwapchain::_create`, `Platform/GpuSwapchain.cpp:150`) and nothing else notices.

Check yourself: why are the views shown with uv {0, 0} to {1, 1}, when they were {0, 1} to {1, 0}? Why does `ImageTextures::Release` come before the shutdown of the backend?

## Step 9. The shaders and the tests (40 minutes)

Read: the shader section of the root `CMakeLists.txt` (`:157-181`), one vertex shader (`Shaders/GlslShaders/vertex.glsl`), `Tests/Support/GpuTest.*`, `Tests/Gpu/GpuDeviceTests.cpp`,
`Tests/Unit/ShaderSourceTests.cpp`.

What it shows: shaders are compiled when the engine is built (`glslc`), one `.spv` for each stage, rebuilt when an included file changes. The GLSL is for Vulkan only. The tests run on a device with the validation
layer, and a test fails if the layer says anything: this is how the bugs of phase 3 were found. What cannot be run without a GPU is read as text.

OpenGL did instead: the driver compiled the GLSL when the program started (`Shaders/Shader.cpp`), and a wrong shader was a log message at run time.

Try: put a typo in `vertex.glsl` and build: the build fails with the line, and nothing reaches the GPU.

Check yourself: what is the one test that fails today, and why is it not about Vulkan? What does `GpuTest::TearDown` look for in the log, and what does it leave alone?

## What is left

- Phase 9 of the plan: what Vulkan allows and OpenGL did not (a compute queue for the physics while the frame draws, recording on other threads). Not done, and not measured: there is no timing of the
  OpenGL version next to this one, so the port does not claim to be faster or slower.
- The rope test (`GpuPhysicsSystemTest.ARopeThatCollidesWithItselfDoesNotFallIntoItself`) has a threshold measured on another GPU.
- The offsets of the members of the uniform blocks against the C++ structs are not checked by a test any more (the sizes are, with `static_assert`).
- Things worth reading next, when the steps are done: the specification chapter "Synchronization and Cache Control", and the blog "A Tour of the Vulkan Memory Model" by Hans-Kristian Arntzen.
