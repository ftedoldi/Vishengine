# Study: the engine on Vulkan

Everything that the port from OpenGL 4.6 to Vulkan 1.3 put in the engine, explained from the start: what each piece is, why Vulkan needs it,
what OpenGL did in its place, and where it is in the code. It is written against the code after the second review, of 2026-12-22
(`Docs/Vulkan.md`, "Second review"). The sandbox (`Docs/VulkanSandboxStudy.md`) shows the same objects in 1,500 lines with nothing around
them: read it first if a word here is new.

How to work: 16 steps, about 14 hours. A step has what to read, the explanation, what OpenGL did, one thing to try, and questions with their
answers. The code is named by file and function, not by line: lines move. Run what you read:

    cmake --build build/debug --target Vishengine VishenginePlayer VishengineGpuTests VishengineUnitTests
    build/debug/Vishengine/VishenginePlayer.exe        # the scene, without the editor
    build/debug/Vishengine/Vishengine.exe              # the editor
    build/debug/Tests/VishengineGpuTests.exe --gtest_filter=GpuDeviceTest.*

A message that starts with `[error] Vulkan:` or `[warning] Vulkan:` comes from the validation layer. `[info] Vulkan loader: ...` says how Vulkan
is installed on this computer (the SDK is only unpacked): it is expected. The old OpenGL code is in `git show 489eef9:<path>`.

## The words

Each is explained again where it is first used. This list is for looking one up.

- **GPU, CPU, driver.** The GPU runs shaders. The CPU runs the engine. The driver is the software of the GPU maker that receives the calls of
  the engine and turns them into work for the GPU.
- **Handle.** A value that names an object that the driver owns (`VkBuffer`, `VkImage`). The engine holds the handle, not the object.
- **Command buffer.** A list of commands (copy, dispatch, draw, barrier) that the CPU records. Recording runs nothing.
- **Queue, submission.** A queue is where command buffers are sent to be run. A submission is one call that sends them. The GPU runs the
  submissions of a queue in the order they were sent, some time after the call returns.
- **Shader, SPIR-V.** A shader is a program that the GPU runs. SPIR-V is the binary form that Vulkan takes it in. `glslc` compiles GLSL text to it.
- **Pipeline.** The shaders of a dispatch or a draw, together with the fixed settings of the draw, as one object made once.
- **Compute shader, dispatch.** A compute shader reads and writes buffers. A dispatch runs it a number of times in parallel.
- **Draw, render target.** A draw runs a vertex shader for each vertex and a fragment shader for each covered texel. The render target is the
  set of images that the draw writes: colors and a depth.
- **Buffer, image.** A buffer is a block of GPU memory seen as bytes. An image is GPU memory seen as a grid of texels, with a format.
- **Texel, format, mip level.** A texel is one element of an image. The format says what a texel holds. A mip level is a smaller copy of the
  image, half the size of the level before, that is read when the image is drawn small.
- **Descriptor, binding.** A descriptor tells a shader which buffer or image it finds at a number. The number is the binding.
- **Push constants.** A few bytes that are recorded in the command buffer itself and that the shaders read as a block.
- **Layout (of an image).** How the GPU arranges the texels of an image for one use: being drawn on, being sampled, being copied. An image is
  in one layout at a time, and a command changes it.
- **Barrier.** A command that says: what came before must be finished, and what it wrote must be visible, before what comes after starts.
  It is also the command that changes the layout of an image.
- **Stage, access.** A stage is a step of the GPU's work (compute shader, vertex shader, transfer, which is a copy). An access is what a stage
  does to memory (read as a storage buffer, write by a copy). A barrier names stages and accesses on both of its sides.
- **Semaphore.** An object that one piece of GPU work signals and another waits for. A binary semaphore is signalled or not. A timeline
  semaphore holds a number that only goes up.
- **Swapchain.** The images of a window. The engine takes one, draws on it, and gives it back to be shown.
- **Staging memory.** Memory that the CPU can write and the GPU can copy from. Data goes through it on its way to GPU memory that the CPU
  cannot reach.
- **Validation layer.** A library between the engine and the driver that checks every call. The driver checks almost nothing.

## The map

The engine has two layers for the GPU. Only the first one calls Vulkan (`Architecture.OnlyThePlatformSpeaksVulkan` checks it).

| Layer | What is in it |
|---|---|
| `Platform/Gpu/` | `GpuDevice`, `GpuCommands`, `GpuBuffer`, `GpuImage`, `GpuPipeline`, `GpuSwapchain`, and the parts they use |
| Everything above | the renderer, the physics, the assets, the systems, the editor: they ask through the classes of `Platform/Gpu/` |

| Class | What it owns | OpenGL had |
|---|---|---|
| `GpuDevice` | the connection to the driver and the GPU, the queue, the memory allocator, the command buffer that is sent next, the count of submissions | the context of the window |
| `GpuCommands` | what is bound, and what the command buffer was told of it | the calls themselves, and the state of the context |
| `GpuHostBuffer` | memory that the CPU reads, for readbacks | inside `glGetBufferSubData` |
| `GpuBuffer` | a buffer | `GlBuffer` |
| `GpuImage` | an image and its view | a texture, a renderbuffer |
| `GpuSampler` | the name of a way to read an image | a sampler object, or the state of a texture |
| `GpuPipeline` | a compute pipeline or a graphics pipeline | `Shader` (a program) |
| `GpuSwapchain` | the images of the window | the default framebuffer, `glfwSwapBuffers` |
| `GpuReadRequest` | a read of a buffer that does not wait | a fence and `glGetNamedBufferSubData` |
| `GpuTimer` | a measure of GPU time | a `GL_TIME_ELAPSED` query |
| `Framebuffer` | the images of a view | a framebuffer object |

The first two are made of parts. A part has the state that only it changes, and does not know the others: the device and the recorder call
them in the order that Vulkan asks. Each step below reads the parts it is about.

| Part of `GpuDevice` | What it knows | Step |
|---|---|---|
| `VulkanInstance` | the instance and the messages of the validation layer | 2 |
| `ChooseGpu`, `MakeDevice` (`VulkanDevice.h`) | which GPU can run the engine, and what it is asked for | 2 |
| `GpuBindingLayout` | the one layout of every pipeline | 2, 6 |
| `GpuSubmissions` | the queue, the timeline, the command buffers | 3, 4 |
| `GpuRetirementQueue` | what is destroyed when the GPU is done with it | 3 |
| `GpuStagingMemory` | memory that the CPU writes, for uploads | 4 |
| `GpuSamplerCache` | one sampler for each description | 7 |

| Part of `GpuCommands` | What it knows | Step |
|---|---|---|
| `GpuBufferHazards` | what wrote and read buffers since the last barrier | 5 |
| `GpuPipelineState` | the pipelines in use and the push constants | 6 |
| `GpuShaderBindings` | what is bound at each number | 6 |
| `GpuPlaceholders` | what a number holds while nothing is bound to it | 6 |
| `GpuImageLayouts` | the layout of every image | 7 |
| `GpuRenderTarget` | the images that are drawn on, the scope, the clear that waits | 8 |
| `GpuVertexBindings`, `GpuRasterState` | the vertex and index buffers; the viewport and the culling | 8 |

The files whose names start with `Vulkan` hold what the others would write again and again, and no state: `VulkanHandles.h` (`Unique`, a
handle that destroys its object when it goes), `VulkanMemory.h` (a buffer or an image with its memory), `VulkanCalls.h` (a create call with its
check, a list to fill), `VulkanBarriers.h`, and `VulkanTypes.h` (from the words of the engine to the ones of Vulkan).

## Step 1. A frame (40 minutes)

**Read.** `Core/App/Engine.h`: the members from `_window` down, with their comment. `Core/App/Engine.cpp`: the constructor, `BeginFrame`, `Render`,
`EndFrame`. `Core/App/Game.cpp`: `_tick`.

**The idea.** A frame is one pass of the main loop: read the input, simulate, draw, show. With Vulkan, "draw" does not draw. Every system
records commands in one command buffer. At the end of the frame the command buffer is sent to the queue in one submission, and the image of the
window is given to the display. The GPU does the work after the call returns, while the CPU is already recording the next frame.

**In the code.**

1. `Engine` has the window, the device and the swapchain as members, in that order. C++ builds members in the order they are declared and
   destroys them in the opposite one. So the device exists before every object that uses the GPU, and is destroyed after all of them.
2. `Engine::BeginFrame` calls `_device.BeginFrame()`. It waits until the GPU has finished the frame that came two before (step 3 says why two)
   and frees what that frame was still using.
3. `Engine::Simulate` and `Engine::Render` run the systems. Each one gets the recorder with `device.GetCommands()` and records.
4. `Game::_tick` asks the swapchain for the image of the window (`GetImage`) and copies the main view to it (`Framebuffer::PresentToWindow`,
   which is a blit: a copy that scales).
5. `Engine::EndFrame` calls `_swapchain.Present()`, which sends the command buffer and shows the image.

**What OpenGL did.** `Window` made the context. Each `gl` call was recorded and sent by the driver at a time of its choosing, and
`glfwSwapBuffers` showed the frame.

**Try.** In `GpuDevice::EndFrame`, log the serial that `Submit` returns. It grows by one a frame.

**Check yourself.**

- Why is `_device` declared after `_window` and before `_assets`? *The device needs the window system to be started (it asks which GPU can
  show images), and the assets hold buffers and images that are destroyed through the device. Members are destroyed in reverse order.*
- Is anything drawn when `Render` returns? *No. The commands are recorded. They are sent by `Present`, and run by the GPU after that.*

## Step 2. `GpuDevice`: from nothing to a queue (60 minutes)

**Read.** `Platform/Gpu/GpuDevice.cpp`: the constructor first, whose list of members is the list of the steps. Then
`Platform/Gpu/VulkanInstance.cpp`, `Platform/Gpu/VulkanDevice.cpp` and `Platform/Gpu/GpuBindingLayout.cpp` (all).

**The idea.** OpenGL gives a program a context: one object that is the driver, the GPU and all the state. Vulkan has the program build each
part and say what it wants.

1. **Instance** (`MakeInstance`): the connection between the program and the Vulkan library. It is told which Vulkan version the program was
   written for (1.3) and which extensions it uses. An **extension** is a part of Vulkan that is not in the core and must be asked for by
   name. GLFW says which extensions are needed to show images in a window.
2. **Validation** (`UseValidation`): if the validation layer is used, the instance loads it, and a **messenger** (`MakeMessenger`) is the
   function that the layer calls with each message. `DebugCallback` writes them to the log. Synchronization validation is switched on too:
   it looks for missing barriers. The layer is on in a debug build unless `VISHENGINE_VULKAN_VALIDATION=0`, and off in a release build
   unless it is 1.
3. **Physical device** (`ChooseGpu`): one of the GPUs of the computer. The engine takes the first discrete GPU (a card of its own, not the
   one inside the processor) that `Examine` finds able to run it, else the first other.
4. **Queue family** (`FindQueueFamily`): a GPU has groups of queues with the same abilities. The engine needs one family that takes graphics
   commands and compute commands, and can show images when there is a window.
5. **Device** (`MakeDevice`): the connection to the chosen GPU, with one queue. A **feature** is an ability of the GPU that is off until the
   device is made with it on.
6. **Allocator** (`MakeAllocator`, in `VulkanMemory.cpp`): Vulkan separates a buffer from the memory it lives in, and the program must ask
   for memory in large blocks and divide it. The library VMA does that.

**What the engine requires** (`Examine`), and why. The features are written in one list, which `HasFeatures` reads to refuse a GPU and
`AskForFeatures` reads to make the device: what is checked is what is asked for.

| Requirement | What it is for |
|---|---|
| Vulkan 1.3 | the three features below are part of it |
| `dynamicRendering` | drawing without a render pass object: the images to draw on are named when the drawing begins (step 9) |
| `synchronization2` | the newer form of barriers and submissions, where stages and accesses are written together |
| `timelineSemaphore` | counting the submissions (step 3) |
| `shaderDemoteToHelperInvocation` | `discard` in a fragment shader compiles to an instruction that needs it |
| `multiDrawIndirect`, `drawIndirectFirstInstance` | one draw call that reads many draws from a buffer (step 11) |
| push descriptors (an extension) | giving shaders their buffers inside the command buffer (step 6) |
| 128 bytes of push constants | the largest block of constants of a shader |
| 10 storage buffers in one stage | the contact shaders of the physics use ten |
| a 32-bit depth format that can be drawn on and filtered | the depth of the views and the shadow map |

**The layout that every pipeline shares** (`GpuBindingLayout`). A **descriptor set layout** is the list of
what the shaders of a pipeline can find at each binding: the number and the kind (storage buffer, uniform buffer, image with sampler). A
**pipeline layout** is that list plus the size of the push constants. The engine makes one of each, with every binding of
`Shaders/GlslShaders/Common/Bindings.h`, and gives it to every pipeline. Step 6 says what this buys.

**What OpenGL did.** `Window` asked for a 4.6 context. The driver chose the GPU and the queue, and every feature of the version was on.

**Try.** Run `VishengineGpuTests --gtest_filter=GpuDeviceTest.FindsAGpu` with `VISHENGINE_VULKAN_VALIDATION=0` and without: the log line
`Vulkan 1.4.x on ...` ends with `, with validation` only in the second.

**Check yourself.**

- What is the difference between a physical device and a device? *The physical device is the GPU, which can only be asked about. The device
  is the connection to it that the engine made, with the features it asked for: every other object is made with it.*
- Why does the engine refuse a GPU at start, and not when the missing thing is used? *At start it can say which GPU lacks what. Later it
  would be a validation message in the middle of a frame, or wrong pictures.*

## Step 3. Serials, frames in flight, and destroying late (60 minutes)

**Read.** `Platform/Gpu/GpuSubmissions.cpp` and `Platform/Gpu/GpuRetirementQueue.cpp` (all). `Platform/Gpu/GpuDevice.cpp`: `Submit`, `WaitFor`,
`FlushAndWait`, `WaitIdle`, `BeginFrame`, `EndFrame`, `Retire`, `CollectGarbage`; `KeepUntilDone` in the header.
`Tests/Gpu/GpuDeviceTests.cpp`: the first four tests.

**The idea.** The GPU works later than the CPU asks. Three questions follow, and one mechanism answers all of them.

- How does the CPU know that the GPU has finished something?
- How far ahead of the GPU may the CPU run?
- When is it safe to destroy an object that recorded commands still use?

**The mechanism: a serial.** Every submission gets a number, its **serial**: 1, 2, 3... `GpuSubmissions` has one timeline
semaphore, a counter on the GPU side that starts at 0. Each submission is told to set the counter to its own serial when all its commands
are done (`Submit`: the first entry of `signals`). So at any time the counter is the serial of the last finished submission:
`GetCompletedSerial` reads it, `IsComplete(serial)` compares, and `WaitFor(serial)` sleeps until the counter reaches the serial.
`GetCurrentSerial` is the serial that the commands being recorded now will have when they are sent.

**Two frames in flight.** `EndFrame` remembers the serial of each frame in a ring of two (`_frameSerials`, `VE::Gpu::FramesInFlight`).
`BeginFrame` waits for the serial that was stored in the slot it is about to use again: the frame two before. So while the GPU runs frame N,
the CPU records frame N+1, and it cannot start N+2 until N is done. With one frame in flight the CPU would wait for the GPU at every frame,
and each would be idle half the time. With many, the input would be seen many frames late.

**Destroying late.** When a `GpuBuffer` is destroyed, commands that were recorded (or sent, and not yet run) may still name its handle.
Destroying the Vulkan object at once would be an error. So `Retire` stores a function that destroys it, with the serial of the commands
being recorded now: the last ones that can name it. `CollectGarbage` runs the functions whose serial the counter has passed
(`GpuRetirementQueue`). Every object of the GPU in the engine dies this way. Most of them have an owner that destroys them (`Unique`,
`AllocatedBuffer`): `KeepUntilDone` takes the owner itself, and lets it go when the serial is done.

**The waits.** `FlushAndWait` sends what is recorded and waits for it: after it, the GPU has done everything. It is what a read needs
(the CPU wants bytes that the GPU has not produced yet), and it costs the time of everything that was pending, so it is not for every frame.
`WaitIdle` is the same for destructors: it logs a failure, and does not throw, because an exception that leaves a destructor ends the program.
It also waits for the display (`vkDeviceWaitIdle`): the serials count submissions, and showing an image is not one.

**What OpenGL did.** The driver kept every object alive while a command used it, decided by itself how far ahead to let the CPU run, and
`glFinish` or a fence told the CPU that the GPU was done.

**Try.** In `GpuDeviceTest.ARetiredObjectIsDestroyedOnceTheGpuHasPassedIt`, replace `device.FlushAndWait()` with `device.Submit()`: the
last expectation fails. The commands were sent, but nothing waited for them and nothing collected the garbage.

**Check yourself.**

- What is the difference between "submitted" and "complete"? *Submitted: the call that sent the commands returned. Complete: the GPU ran
  them, and the timeline counter has reached their serial.*
- Why does `Retire` use the serial of what is being recorded, and not the last submitted one? *The command buffer being recorded may name
  the object too, and it is sent later, with that serial.*
- What happens if `WaitFor` is given the serial of the commands being recorded? *They are not sent, so they would never be done: `WaitFor`
  sends them first.*

## Step 4. Buffers: writing them and reading them (70 minutes)

**Read.** `Platform/Gpu/GpuBuffer.h` and `.cpp` (all). `Platform/Gpu/GpuSubmissions.cpp`: `GetCommandBuffer`, `Submit`, `Recycle`.
`Platform/Gpu/GpuCommands.cpp`: `_getCommandBuffer`, `Update` (of a buffer), `Copy`, `Clear`, `Read`, `CopyToHost`, `Rebind`, `Unbind` (of a
buffer), `_stage`. `Platform/Gpu/GpuStagingMemory.cpp`, `Platform/Gpu/GpuHostBuffer.cpp`, `Platform/Gpu/GpuReadRequest.cpp`.

**The idea.** A `GpuBuffer` is memory on the GPU. The CPU has no pointer to it. Everything the CPU does with it is a command: write these
bytes, copy from that buffer, copy to a place I can read. A command runs in its turn among the other commands, so "write, dispatch, write,
dispatch" means what it says.

**A buffer** (`GpuBuffer`). It has a usage (what it can be bound as: storage, uniform, vertex, index, indirect) and maybe a storage, which
is the Vulkan buffer and its memory. Four functions change the storage, and each retires the old one:

| Function | The size after | What it held |
|---|---|---|
| `Reallocate(bytes)` | these bytes | lost |
| `Reserve(bytes)` | at least these bytes; twice the old size if it has to grow | lost if it grows |
| `Grow(bytes)` | these bytes, never less than before | kept: a command copies it |
| `SetData(elements)` | the bytes of the elements | the elements |

What was bound to the old storage is bound to the new one (`GpuCommands::Rebind`, which finds it by the id of the buffer, `GetId`), so the
buffer stays bound across a new storage, as an OpenGL buffer did. A buffer that is destroyed unbinds itself (`Unbind`), and one with no
storage binds a placeholder of zeros (step 6) until it gets some.
A `const GpuBuffer` can be written: `const` is about the storage (the handle and the size), not about the bytes in it.

**The command buffer** (`GpuSubmissions::GetCommandBuffer`, `GpuCommands::_getCommandBuffer`). The device owns it. It begins one the first
time something asks for it, and `GpuDevice::Submit` ends it and sends it; the next command starts a new one. A command buffer that was
sent is used again when the GPU is done with it (`GpuSubmissions::Recycle`, which `CollectGarbage` calls). A new command buffer knows
nothing: no pipeline, no bindings, no viewport. So the parts of the recorder keep what the engine has set (it is the state of OpenGL's
context) and what this command buffer has not been told yet. The recorder sees that the command buffer is a new one because the serial of
the device changed, and says so to the parts (`_invalidate`): each tells it again when a dispatch or a draw needs it (`Push`).

**Writing** (`Update`). There are two ways, and the size decides.

- Up to 8192 bytes: `vkCmdUpdateBuffer` copies the bytes into the command buffer itself. Nothing else is needed.
- More: the bytes are copied (`memcpy`) into **staging memory**, which the CPU can write, and a command copies from there to the buffer.
  The staging memory must stay untouched until the GPU has run that copy.

**Staging memory** (`GpuStagingMemory`). It is made of chunks of 16 MB. `Write` copies the bytes into a chunk that the commands being
recorded already use; else into one that the GPU is done with (its serial is complete); else into a new one. Then it **flushes** them: some
kinds of memory keep what the CPU wrote in a cache that the GPU does not read, until they are told to write it out. A chunk is stamped with
the serial of the commands being recorded. `Trim`, which the device calls, frees a chunk when 120 submissions passed since it was used.

`GpuCommands::_stage` is who asks for it. It sends and waits (`FlushAndWait`) when the commands being recorded already read more than 64 MB:
loading a large scene then needs 64 MB of staging memory, not the size of the scene. That is why it is called before the command buffer is
asked for: it may end it.

**Reading** (`Read`, `CopyToHost`). The CPU cannot read GPU memory either. A command copies the bytes to a `GpuHostBuffer`, which is memory
that the CPU can read, and the CPU reads it when the GPU has run the copy.

- `Read` waits: copy, `FlushAndWait`, read. Simple, and slow: the CPU stops until the GPU has done everything that was pending.
- `GpuReadRequest` does not wait. `Request` records the copy and remembers the serial. `IsReady` asks whether that serial is complete.
  `Take` reads the bytes. The cloths get their bounding boxes this way, a frame or two late (step 12).

**What OpenGL did.** `glNamedBufferSubData` and `glGetNamedBufferSubData`. The driver had its own staging memory and its own waits.

**Try.** Run `GpuDeviceTest.ALoadLargerThanTheStagingBudgetIsSentInParts`. Then remove the `FlushAndWait()` from `GpuCommands::_stage` and run
it again: it fails, because the staging memory grew to the size of the whole load (128 MB) where 64 MB is the limit.

**Check yourself.**

- Why can the staging chunk of an upload not be reused at once? *The GPU copies from it later, when it runs the command. Until then its
  bytes are the data.*
- What does a `GpuReadRequest` hold if the buffer is written again right after `Request`? *What the buffer held at the request: the copy is
  recorded before the write, and commands run in order.*
- Why is `SetData` with the same size not a new buffer? *An update is ordered among the commands like everything else, so the old bytes
  need no storage of their own. Only a new size needs new storage.*

## Step 5. Barriers for buffers (60 minutes, the hard part)

**Read.** `Platform/Gpu/GpuBufferHazards.cpp` (all), and every place of `Platform/Gpu/GpuCommands.cpp` that calls it (`_hazards`: `Update`,
`Copy`, `Clear`, `CopyToHost`, `Dispatch`, `_prepareToDraw`). `Docs/Vulkan.md`, "Review", the first list.

**The idea.** The GPU does not run commands one at a time. It runs them in stages and overlaps them: the copy of one command and the
compute shader of the next may run together. The order of the commands says in which order they start, not that one ends before the next
starts. If a second command reads what a first one writes, the program must say so, with a **barrier**: a command between the two that
names what must be finished (stages and accesses on the source side) before what may start (stages and accesses on the destination side).
Without it, the second may read old bytes. That is called a **hazard**.

**The rule of the engine.** OpenGL made the program call `glMemoryBarrier` by hand after a dispatch. Here nobody above `Platform/` writes a
barrier. `GpuBufferHazards`, a part of the recorder, keeps two flags and makes the barrier itself.

- `_hasPendingWrites`: something wrote buffers since the last barrier (an update, a copy, a fill, a dispatch).
- `_hasPendingReads`: something read buffers since the last barrier (a draw, the source of a copy).

The recorder tells it about every command that touches buffers: `BeforeRead` or `BeforeWrite` before recording the command, and `AfterRead` or
`AfterWrite` after. The two that come before make the barrier, when one is needed:

| What is pending | The command only reads | The command writes |
|---|---|---|
| nothing | no barrier | no barrier |
| reads | no barrier (two reads do not disturb each other) | barrier |
| writes | barrier | barrier |

The barrier is one for all buffers (a `VkMemoryBarrier2`): it does not say which buffer. Its source side names the stages that could have
written (compute shader, transfer) or read (vertex input, vertex and fragment shader, indirect draw, transfer). Its destination side names
every stage that touches buffers. A dispatch counts as a write, because the recorder does not know which of its buffers a shader writes.

So fifty dispatches in a row have forty-nine barriers between them, a hundred draws in a row have none, and an update after the draws has one.

**Across frames.** The flags are not cleared when a command buffer ends. The GPU may still be running the frame before when the next one is
recorded (two frames in flight), and the first write of a frame must wait for the draws of the last one. A barrier reaches back over
earlier submissions on the same queue.

**What checks it.** The validation layer was measured: it sees a missing barrier between commands that name a buffer (copies, updates,
vertex and index buffers, indirect draws), also across two submissions. It does not see what a shader reads and writes through its
bindings. So the tests also count barriers (`GetStatistics().BufferBarriers`) and check results.

**What OpenGL did.** `glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT)` after each dispatch, written by hand after it.

**Try.** Put `return;` as the first line of `GpuBufferHazards::_recordBarrier` and run `VishengineGpuTests
--gtest_filter=GpuDeviceTest.*:GpuDrawTest.*`. Read which tests the layer fails, and which fail only because the numbers are wrong
(`DispatchesOneAfterTheOtherSeeWhatTheOnesBeforeWrote`: the layer says nothing, and the buffer holds 6 where 50 dispatches should have left
50). Take the line out again.

**Check yourself.**

- Two draws read the same vertex buffer. Why is there no barrier between them? *Neither writes. Reads at the same time are not a hazard.*
- Why is a dispatch treated as a write even if its shader only reads? *The recorder cannot see what the shader does with its buffers. A
  barrier too many costs little; one too few is a wrong result.*
- Why is "the validation layer says nothing" not a proof? *It cannot see accesses through bindings. The barrier counts and the results are
  the other half of the proof.*

## Step 6. Pipelines, bindings and a dispatch (60 minutes)

**Read.** `Platform/Gpu/GpuPipeline.cpp`: `Compute`, `MakeShaderModule`. `Shaders/GlslShaders/Common/Bindings.h`, `Platform/Gpu/GpuBindings.h`.
`Platform/Gpu/GpuCommands.cpp`: `BindStorageBuffer`, `Use`, `SetPushConstants` (in the header), `Dispatch`, `DispatchFor`, `_pushState`.
`Platform/Gpu/GpuShaderBindings.cpp`, `Platform/Gpu/GpuPipelineState.cpp`, `Platform/Gpu/GpuPlaceholders.cpp` (all). One shader:
`Shaders/GlslShaders/Particles/ParticleCarry.glsl`.

**The idea.** A shader names what it reads by number: `layout (binding = 3) buffer ...`. Before it runs, something must say which buffer is
number 3. In OpenGL that was `glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, buffer)`, and it stayed so until changed. Vulkan has no such
state. It has **descriptors**: records that say "binding 3 is this buffer", grouped in sets, which a command attaches to the command buffer.

**One list of numbers.** OpenGL counted storage buffers, uniform blocks and textures each from 0. A Vulkan set has one list. So every
resource of the engine has one number, written once in `Bindings.h`, which the shaders include and C++ reads. The kinds have ranges: storage
buffers 0 to 9, uniform blocks from 10, samplers from 14, samplers that compare a depth from 16, 17 numbers in all. `KindOf`
(`GpuBindings.h`) gives the kind of a number.

**One layout, and push descriptors.** Usually each pipeline has its own list, and sets are allocated from pools and updated. The engine
does something simpler. Every pipeline has the same layout (step 2), with all 17 numbers. And the set is not allocated: a **push descriptor**
writes the descriptors straight into the command buffer (`vkCmdPushDescriptorSetKHR`). `GpuShaderBindings` is a table of what is bound at
each number. `BindStorageBuffer` only writes the table and marks the number dirty. Before a dispatch or a draw, `GpuShaderBindings::Push`
pushes the dirty numbers. Because the layout is the same for every pipeline, what was pushed stays valid when the pipeline changes.

**Placeholders.** Vulkan wants a real buffer or image at every number that the shader in use declares. OpenGL read zeros from an unbound
number. `GpuPlaceholders` has a buffer of zeros, a white texel and a far depth, and every number starts bound to one of them. A buffer
that is destroyed while bound, or has no storage, falls back to the placeholder.

**A pipeline** (`GpuPipeline::Compute`). The SPIR-V file is read, wrapped in a shader module (the form the driver takes), and a pipeline is
made from it with the shared layout. The module is destroyed at once: the pipeline has its own copy. This is where the driver compiles the
shader for the GPU, so it is done once, when the engine starts.

**Push constants** (`SetPushConstants`). A shader's few changing numbers (how many particles, which step) are a struct of up to 128 bytes.
The recorder keeps the bytes, and `vkCmdPushConstants` writes them into the command buffer before the next dispatch or draw. The C++ struct
has the same members at the same offsets as the `push_constant` block of the shader; `Tests/Unit/ShaderBlockTests.cpp` checks the shader
side, and a `static_assert` next to the struct checks the C++ side.

**A dispatch** (`Dispatch`). In order: end the render target scope if one is open (a dispatch cannot be inside it), the barrier (`BeforeWrite`),
then `_pushState`: bind the pipeline if this command buffer does not have it, push the constants if they changed, push the dirty
descriptors. Then `vkCmdDispatch`.

**Workgroups.** A dispatch does not say how many times the shader runs, but how many **workgroups** do: groups of invocations that the GPU
runs together, whose size is written in the shader (`local_size_x`). The shaders that do one element in each invocation all have groups of 64
(`ComputeGroups.h`, which C++ includes too). `DispatchFor(count)` rounds up to whole groups, and the shader leaves out the invocations past
the last element: that is the `if` at the start of each `main`.

**What OpenGL did.** `Shader` compiled GLSL when the engine started. `glUseProgram`, `glBindBufferBase`, a uniform buffer for the constants,
`glDispatchCompute`.

**Try.** In `Bindings.h` give `ParticleVelocityBinding` the number 0, as `ParticlePositionBinding`, and run
`VishengineUnitTests --gtest_filter=*ShaderResources*` (the test reads the sources, so nothing is built): it names the shaders where two
resources now share a number. Put it back.

**Check yourself.**

- Why does every pipeline have the same layout? *So that what is bound is a property of the recorder, not of a pipeline: binding a buffer
  and then changing the pipeline works, as it did in OpenGL. The cost is that each pipeline declares 17 numbers it mostly does not use.*
- What does `BindStorageBuffer` record in the command buffer? *Nothing. It writes the table. The descriptors are pushed by the next
  dispatch or draw.*
- Where did the old code keep push constants? *In a small uniform buffer that `Shader::SetPushConstants` wrote before each dispatch.*

## Step 7. Images, layouts, textures and samplers (70 minutes)

**Read.** `Platform/Gpu/GpuFormat.h`, `Platform/Gpu/GpuImage.h` and `.cpp`, `Platform/Gpu/GpuImageLayouts.cpp` (all), `Platform/Gpu/GpuSampler.h`.
`Platform/Gpu/GpuCommands.cpp`: `Update` (of an image), `GenerateMipmaps`, `Blit`, `ReadImage`, `PrepareToSample`, `BindTexture`.
`AssetStores/Texture.cpp`: `_fromTexels`. `Platform/Gpu/GpuSamplerCache.cpp`.

**The idea.** An image is memory with a shape: a width, a height, a format, and maybe mip levels. Shaders do not read it by offset. They
**sample** it: they give a position from 0 to 1 and get a color, filtered between the texels around it.

**An image** (`GpuImage`). It is made with a `GpuImageSpec`: size, `GpuFormat`, mip levels, and usage (sampled, drawn on as color, drawn on
as depth). Every image can also be copied from and to. With the image comes a **view**: the object that shaders and render targets are
given, which says which levels of the image they see. Here it is always all of them. `GetId` is a number that no other image had: a handle
can come back after its image is destroyed, so what is kept for an image (the editor's textures) is kept by the id.

**Formats** (`GpuFormat`). `R8`, `RG8`, `RGBA8` (8 bits a channel, read as numbers from 0 to 1), `BGRA8` (the same in the order of a
window), `R32UInt` (one integer, for the picker), `Depth32` (a depth as a float). Above `Platform/` no Vulkan name is used:
`Platform/Gpu/VulkanTypes.cpp` turns these into Vulkan's.

**Layouts** (`GpuImageLayouts`). The GPU stores the texels of an image differently for different uses, and the program must say which use
comes next. The layouts the engine uses:

| Layout | The image is |
|---|---|
| undefined | new, or its contents do not matter |
| transfer destination | written by a copy |
| transfer source | read by a copy |
| color attachment, depth attachment | drawn on |
| shader read only, depth read only | sampled by shaders |
| present source | shown in the window |

A change of layout is a barrier (`VE::Gpu::RecordLayoutChange`): it waits for the stages that used the image in the old layout (`ScopeOf` lists them
for each layout) and it is itself a write of the image. OpenGL had none of this. Here the class remembers the layout of every image by its
handle, and `Transition` records a change only when the image is in another layout. Nothing above `Platform/` names a layout.

**Uploading a texture** (`Texture::_fromTexels`). The file has 1 to 4 channels. Three become four (a format of three channels is not on
every GPU). The image is made with a full mip chain: the number of levels is the number of bits of the larger side. `Update` copies the
texels of level 0 through staging memory. `GenerateMipmaps` makes each next level from the one before with a blit that halves the size:
the level before is moved to "transfer source", the level being made is "transfer destination", and at the end all are "shader read only".

**Samplers** (`GpuSamplerDesc`, `GpuSampler`). How an image is read is not part of the image: the filter (nearest texel, or a mix of the
four around), what is read outside 0 to 1 (repeat, clamp to the edge, a border color), whether mip levels are used, and whether the read
compares a depth (for shadows). `GpuDevice::GetSampler` makes one Vulkan sampler for each different description and keeps it. A
`GpuSampler` is the name of one: it is copied freely and owns nothing.

**Binding** (`BindTexture`). It writes the table: this image, this sampler, at this number. The image is moved to its read layout by the
next draw (`_prepareToDraw`), not here: a layout cannot be changed while a render target is open.

**What OpenGL did.** `glTextureStorage2D`, `glTextureSubImage2D`, `glGenerateTextureMipmap`, `glTextureParameteri` for the filters,
`glBindTextureUnit`. No layouts.

**Try.** `VishengineGpuTests --gtest_filter=GpuDrawTest.MipmapsAreMadeFromTheFirstLevel`. Then in `GenerateMipmaps` remove the last
`RecordLayoutChange` (the one for the last level) and run it again: the layer should say that the last level is sampled while it is
still in the layout of a copy. (Expected from the rules; not run for this document.)

**Check yourself.**

- Why is a view needed, if the engine always shows the whole image? *Vulkan gives shaders and render targets a view, never an image. The
  view also says how the format is read (as color or as depth).*
- Why does `GenerateMipmaps` need levels in different layouts? *Each blit reads one level and writes the next. A level cannot be a source
  and a destination layout at once, so the levels are moved one by one.*
- Why is the sampler apart from the image? *The same image can be read in more than one way: the shadow map is read with a comparison by
  the scene shader, and the same image can be shown as a plain depth picture with another sampler.*

## Step 8. Render targets and draws (70 minutes)

**Read.** `Platform/Gpu/GpuCommands.cpp`: `SetRenderTarget`, `SetViewport`, `ClearRenderTarget`, `SetCullBackFaces`, `Draw`,
`DrawIndexedIndirect`, `_prepareToDraw`, `EndRendering`, `BeginRenderingForOthers`. `Platform/Gpu/GpuRenderTarget.cpp` (all),
`GpuVertexBindings.cpp`, `GpuRasterState.cpp`. `Platform/Gpu/GpuPipeline.cpp`: `Graphics`. `Platform/Gpu/Framebuffer.cpp`: `Bind`.

**The idea.** A draw writes images. Vulkan wants the drawing to happen inside a **rendering scope**: `vkCmdBeginRendering` names the images
(up to four of colors and one of depth here) and says for each whether it is cleared first or keeps what it holds; `vkCmdEndRendering`
closes it. Between the two only draws are allowed: no copy, no dispatch, no barrier. This way of naming the images when drawing begins is
**dynamic rendering**; older Vulkan needed a render pass object made in advance.

**The engine hides the scope.** OpenGL code says `glBindFramebuffer`, then draws, with anything in between. So:

- `SetRenderTarget` only remembers the images (`GpuRenderTarget::Set`).
- The first draw opens the scope (`_prepareToDraw` calls `GpuRenderTarget::Begin`).
- Anything that cannot be inside closes it: every copy, update, dispatch and read gets its command buffer from
  `_getCommandBufferOutsideScope`, which ends the scope first (`GpuRenderTarget::End`).
- When the scope closes, the images that shaders may read are moved to their read layout, so that sampling them later needs nothing.

**The clear.** `ClearRenderTarget` does not record anything. The render target keeps the colors and the depth, and the scope that the
next draw opens clears as it begins (the "load operation" of each image is "clear" in place of "keep"). A pass is then one scope: clear and
draws together. If no draw follows, the clear is still done, in a scope of its own, when the target changes, when one of its images is
used for something else, or when the command buffer ends (`EndRendering`).

**A graphics pipeline** (`GpuPipeline::Graphics`). Besides the two shaders it fixes: what the vertices are, triangles or lines, which side
of a triangle is the front (counter-clockwise), the depth test (less, and written) when there is a depth image, no blending, and the
formats of the images it will draw on. Three things are left **dynamic**, set while recording: the viewport, the scissor (the rectangle
outside which nothing is written) and whether back faces are culled. So one pipeline serves one-sided and two-sided materials.

**Vertices** (`GpuGraphicsState::VertexBuffers`). The pipeline is told what each vertex buffer holds: one attribute for each buffer
(`Float2` or `Float3`), the buffer at number N feeding the shader's input at location N. The meshes say theirs in `VE::Mesh::VertexFormats`:
positions, texture coordinates, normals. A pipeline lists only what its shader reads (the shadow pass: positions only).

**Before each draw** (`_prepareToDraw`), in order:

1. Each bound texture is moved to its read layout, unless it is one of the images being drawn on.
2. If buffers were written and no barrier followed, the barrier is made now (both of these close the scope if it is open).
3. The scope is opened if it is not.
4. `_pushState`: pipeline, push constants, descriptors (step 6).
5. Viewport and scissor, culling, vertex buffers and the index buffer, each only if this command buffer does not have them.

**Y up.** In OpenGL's result y grows upwards; in Vulkan's it grows downwards. The engine keeps y up without touching a shader: the
viewport is given with a negative height, which flips the picture. What is drawn is stored from its top row, as textures are, so images
shown by the editor and sampled by shaders are not flipped.

**Draws.** `Draw` draws vertices. `DrawIndexedIndirect` draws many meshes with one call: each draw is five integers in a buffer (how many
indices, how many instances, where they start), written by the culling shader (step 11).

**For others** (`BeginRenderingForOthers`). ImGui records its own Vulkan commands. It is given the command buffer with the scope open, and
the recorder then forgets what this command buffer was told: the next draw tells everything again.

**What OpenGL did.** `glBindFramebuffer`, `glViewport`, `glClear`, `glEnable(GL_CULL_FACE)`, `glMultiDrawElementsIndirect`. The state that a
pipeline fixes was set call by call before each draw.

**Try.** `VishengineGpuTests --gtest_filter=GpuDrawTest.AClear*`. Then make `ClearRenderTarget` end with `EndRendering();` and run again:
`AClearAndTheDrawsAfterItAreOneScope` fails with 2 scopes where it expects 1, which is how the code was before the review.

**Check yourself.**

- Why is the scope not opened by `SetRenderTarget`? *Passes update buffers and dispatch between setting the target and drawing. Those cannot
  be inside a scope, so it would be closed at once and opened again.*
- Why are images moved to a read layout when the scope closes? *A layout cannot change inside a scope. If the next pass samples the image
  while drawing, the change must already be done.*
- What is in a graphics pipeline that was a `glEnable` or a `glBindVertexArray` in OpenGL? *The depth test, the front face, blending, the
  kind of primitive, and the layout of the vertices.*

## Step 9. The swapchain (60 minutes)

**Read.** `Platform/Gpu/GpuSwapchain.h` and `.cpp` (all). `Platform/Gpu/GpuDevice.cpp`: `WaitForImage`, and `Submit` again.
`Tests/Gpu/GpuSwapchainTests.cpp`.

**The idea.** The images shown in a window belong to the window system, not to the engine. A **surface** is the window as Vulkan sees it.
A **swapchain** is a small set of images (three on this computer) for that surface. Each frame the engine **acquires** one (asks which image it may
use), draws on it, and **presents** it (gives it back to be shown).

**Making it** (`_create`, and the `Choose...` functions above it). The engine asks the surface what it can do
(`vkGetPhysicalDeviceSurfaceCapabilitiesKHR`) and chooses:

- the size: the one of the window;
- the format: BGRA8 or RGBA8, the first that the surface has, chosen once when the swapchain object is made;
- the number of images: one more than the minimum;
- the **present mode**: FIFO shows one image per refresh of the display and makes the engine wait (vsync on); IMMEDIATE shows at once.

It is made again when the window changes size or vsync changes. The old one is passed to the new one, and the GPU and the display are waited
for first (`WaitIdle`): frames in flight still use the old images. A minimized window has no size and gets no swapchain; `GetImage` then returns null.

**A frame, and its two semaphores.**

1. `GetImage` calls `vkAcquireNextImageKHR`. It returns the index of an image at once, but the display may still be showing that image. A
   semaphore, `_imageAvailable`, is signalled when the display lets go.
2. The swapchain gives that semaphore to the device (`WaitForImage`). The next submission, whichever it is, waits for it before the stages
   that first write the image (a copy, or drawing: `VE::Vulkan::ImageFirstUseStages`). The device keeps the wait, so a read that sends
   commands in the middle of a frame carries it too.
3. The frame draws on the image. Its layout is unknown after an acquire, so the recorder is told that what it holds is not needed
   (`Discard`): the first use starts from "undefined".
4. `Present` moves the image to the "present source" layout and ends the frame (`EndFrame`), giving the submission a second semaphore to
   signal when its commands are done: `_renderFinished`.
5. `vkQueuePresentKHR` waits for that semaphore and shows the image.

There is one `_imageAvailable` for each frame in flight, and one `_renderFinished` for each image.

**When it goes stale.** Acquire and present can answer "out of date" (the window changed; the swapchain cannot be used) or "suboptimal"
(it still works but does not match). Both set `_isStale`, and the next `GetImage` makes it again.

**What OpenGL did.** The default framebuffer, which the window system resized by itself, `glfwSwapBuffers` and `glfwSwapInterval`.

**Try.** Run the editor and drag the border of its window: the console panel logs a `Swapchain WxH` line for each new size.

**Check yourself.**

- Why two semaphores? *They order two different pairs: the display and the GPU's first write of the image; the GPU's last command and the
  display showing it. The timeline counter orders the GPU and the CPU, which is a third thing.*
- Why is `_imageAvailable` one for each frame and `_renderFinished` one for each image? *The first is needed before the index of the image
  is known. The second is waited for by the display, which may hold it until that image is shown; a frame slot could come round sooner.*
- Why does making the swapchain again wait for the GPU? *Commands that were sent still draw on the old images.*

## Step 10. `Framebuffer` and the passes (40 minutes)

**Read.** `Platform/Gpu/Framebuffer.h` and `.cpp`. `Core/App/RenderPipeline.cpp`: `Update`. `RenderingComponents/RenderPasses.cpp`: `CullAndBind`.
`Systems/Rendering/ShadowPassSystem.cpp`, `Systems/Rendering/ScenePassSystem.cpp`: `Update` and the constructor. `RenderingComponents/RenderShaders.cpp`.
`RenderingComponents/CameraBuffer.cpp`.

**The idea.** A view of the scene is drawn on images of its own, not on the window: a `Framebuffer` is one or more color images and maybe
a depth image. The main view, the shadow map and the views of the editor are framebuffers. What
is shown in the window is a copy (the Player) or the editor's interface, which shows the views as pictures.

**A pass.** `RenderPipeline::Update` runs the passes in order. Each pass does the same few things for each target it draws:

1. `Framebuffer::Bind`: `SetRenderTarget`, `SetViewport`, `ClearRenderTarget`.
2. `RenderPasses::CullAndBind`: the culling dispatch, then the buffers of the scene (step 11).
3. `Use` its pipeline (`RenderShaders` has all of them).
4. `CameraBuffer::Set`: the view and projection matrices go into a small uniform buffer, bound at `CameraBinding`.
5. Draws.

The shadow pass draws everything from the light into a depth image. The scene pass binds that image at `ShadowMapBinding` with a sampler
that compares (it returns how much of the texel's neighbourhood is lit), or unbinds the number when there is no shadow map (the placeholder
says that everything is lit), and draws each batch of a material with its textures. The lights
are one uniform buffer (`LightsData`, written by `SetupLighting`).

**The formats.** `VE::RenderFormats`: color RGBA8, depth `Depth32`, and `R32UInt` for what the picker writes. A pipeline is made for the
formats of what it draws on, so the framebuffers and `RenderShaders` share these constants.

**What OpenGL did.** The same passes, with `glBindFramebuffer` and programs.

**Try.** In the editor, `Debug` menu, open `Culling Debug View`: a second view of the same scene, drawn on a framebuffer of its own by
the same passes, with the meshes that the main camera draws in green and the others in red (`Docs/FrustumCullingView.md`), and shown by
ImGui as a picture.

**Check yourself.**

- Which commands of a pass are inside the rendering scope? *Only the draws. The culling dispatch and the camera update come before the
  first draw, and the scope opens with it; the clear is done by the scope as it opens.*
- Why does the shadow pipeline list one vertex buffer and the scene pipeline three? *The shadow shader reads positions only. A pipeline
  lists what its shader reads.*

## Step 11. The scene on the GPU: meshes, culling, indirect draws, picking (70 minutes)

**Read.** `AssetStores/MeshStore.cpp`: `Add`, `_allocateVertices`. `RenderingComponents/GpuScene.cpp`: `Update`, `Cull`, `BindForDrawing`,
`_drawCommands`; `DrawBatches` in the header. `RenderingComponents/SceneData.h`, `SceneInstances.cpp`: `Upload`; `SceneDrawList.cpp`: `Rebuild`.
`Shaders/GlslShaders/Scene/CullInstances.glsl`, and in `Common/` `SceneData.glsl`, `SceneInstances.glsl`. `RenderingComponents/MeshPicker.cpp`: `Pick`.

**The idea.** The engine is built for very many objects, so the CPU does not decide object by object what to draw. The GPU does.

**The buffers.**

- `MeshStore` keeps the vertices of all meshes in three vertex buffers (positions, texture coordinates, normals) and their indices in one
  index buffer. A mesh is a range in them. When they are full they grow (`GpuBuffer::Grow`, step 4).
- `SceneInstances` keeps a storage buffer with one entry for each instance (where it is, which drawable it is). Only the ones that changed
  are sent: the ones that are near each other in one upload.
- `SceneDrawables` counts the instances of each drawable (a mesh with a material). It has no buffer.
- `SceneDrawList` keeps what is made from the drawables: a buffer with an entry for each (its bounds, its material), one for the materials,
  and a template of the draw commands: one **indirect draw command** for each drawable (index count, instance count, first index, base
  vertex, first instance), with the instance count at zero.
- `GpuScene` has these three, and for each view a buffer of commands and a list of visible instances.

**Culling** (`GpuScene::Cull`). For each view:

1. The template of the commands is copied into the view's own command buffer.
2. A compute shader runs over all instances. For each instance inside the view's frustum (the pyramid that the camera sees) it adds one
   to the instance count of its drawable's command and writes the instance's index in the view's list of visible instances.

**Drawing** (`BindForDrawing`, `DrawBatches`). The vertex buffers, the index buffer and the scene's storage buffers are bound, and one
`DrawIndexedIndirect` for each material batch tells the GPU: read this many commands from the buffer and run them. A command with an
instance count of zero draws nothing. The vertex shader finds its instance through `gl_InstanceIndex` and the list of visible instances.

The buffer that the compute shader wrote is read by the draws as commands. The barrier between the two is made by the recorder (step 5),
and its destination includes the "indirect draw" stage.

**Picking** (`MeshPicker::Pick`). To know what is under the mouse, the scene is drawn again on a target of one texel: the projection is
moved and scaled so that the texel under the mouse fills the view, the culling leaves almost nothing, and the fragment shader writes the
number of the instance in place of a color, into an image of format `R32UInt`. Then both the number and the depth of that texel are copied
to a `GpuHostBuffer` (`CopyToHost`), with one wait for the GPU, and the CPU reads them.

**What OpenGL did.** The same design: `glMultiDrawElementsIndirect`, the same compute shader, `glReadPixels`-like reads.

**Try.** `VishengineGpuTests --gtest_filter=*CullingEquivalence*`: each test draws a scene with the culling shader and with a copy of it
whose test always passes (`Tests/MakeCullEverything.cmake` writes the copy), and the two pictures must be the same.

**Check yourself.**

- Why is the command template copied for each view? *The compute shader adds to the instance counts. Each view starts from zero, and each
  view needs its own counts.*
- Which stages must the barrier before `DrawIndexedIndirect` cover on its destination side? *The stage that reads the commands (indirect
  draw), and the vertex shader that reads the list of visible instances.*
- Why does the picker wait for the GPU, when the cloths do not? *A click wants its answer in this frame, and it is rare. The cloths ask
  every frame, and can use an answer that is a frame old.*

## Step 12. The physics and the cloths on the GPU (60 minutes)

**Read.** `Physics/Gpu/GpuParticleSolver.cpp`: `Step`, `_beginStep`, `_runSubstep`, `_bind`. `Physics/Gpu/GpuParticleBuffers.cpp`: `Grow`,
`_upload`. `Physics/Gpu/GpuContacts.cpp`: `Grow`, `FindSearchingParticles`, `Solve`.
`RenderingComponents/ClothVertexWriter.cpp`: `Write`, `TakeBounds`. For what the solver computes, `Docs/Physics.md`.

**The idea.** The GPU solver keeps the particles in storage buffers (positions, previous positions, velocities, corrections) and never
brings them to the CPU. A step is a chain of dispatches, each a small compute shader over all particles or all constraints.

**A step** (`GpuParticleSolver::Step`). What changed on the CPU is uploaded (`SetData`, `Update`), a uniform buffer gets the numbers of the
step (`GpuStepUniforms`), the buffers are bound, and then for each substep: move the fixed particles, integrate, solve the constraints, solve
the contacts or update the velocities. That is dozens of dispatches for a frame. Each one must see what the one before wrote, and each gets
its barrier from the recorder without the solver saying anything.

**Growing** (`GpuParticleBuffers::Grow`). When more particles are added than fit, each buffer gets a larger storage: `GpuBuffer::Grow` copies
the old bytes, and a `Clear` fills the rest with zeros. Both are commands, so they run in order with everything else, and the old storage is
retired, not destroyed (step 3). Other classes keep pointers or references to the `GpuBuffer` objects, which stay at the same
address; what changes is the handle inside.

**Clearing** (`GpuContacts::Solve`, `FindSearchingParticles`). The grid of the contacts is reset at each substep. `Clear` fills a buffer
with one repeated word (`vkCmdFillBuffer`). The regions, reset at each step, need two different words in turn, so a buffer that holds the
reset pattern is kept and copied over: a copy on the GPU, with no data from the CPU.

**The cloths** (`ClothVertexWriter`). A cloth is drawn as a mesh whose vertices are its particles. A compute shader writes the positions
and the normals straight into the vertex buffers of `MeshStore`, so the particles never pass through the CPU. The CPU still needs one
thing: the bounding box of each cloth, for culling. The shader computes the boxes into a small buffer, and a `GpuReadRequest` brings them
back without waiting: `Write` asks, and `TakeBounds`, a frame or two later, takes them when `IsReady` says that the GPU has got there.

**What OpenGL did.** The same shaders, with `glDispatchCompute` and a `glMemoryBarrier` after each, `glClearNamedBufferData` for the
clears, and a fence for the read that does not wait.

**Try.** `VishengineGpuTests --gtest_filter=GpuParticleSolverTest.*`: each test builds the same objects in the GPU solver and in the CPU
solver and compares the two.

**Check yourself.**

- What would break if a `GpuBuffer` object were moved to another address? *Whoever kept a pointer to it (`ParticleLines`, `PhysicsEffectsState`)
  would point at nothing. The handle may change; the object stays.*
- Why are the cloth boxes allowed to be late? *They are only used to decide whether the cloth is in view. A box of the frame before is
  nearly the same.*

## Step 13. The editor: ImGui on Vulkan (40 minutes)

**Read.** `Editor/ImGuiVulkanBackend.cpp`, `Editor/ImageTextures.cpp`, `Editor/GUIDrawer.cpp`: the constructor, `BeginFrame`, `Render`.

**The idea.** ImGui is a library that turns the interface into triangles. Its Vulkan backend is a second small renderer: it has its own
pipeline, its own buffers, and it records its own commands. The engine has to give it room in the frame without the two disturbing each other.

- **Start** (`ImGuiVulkanBackend::Init`). The backend is given the instance, the device, the queue, and the format of the image it will
  draw on (the window's), with dynamic rendering: no render pass object.
- **Drawing** (`GUIDrawer::Render`). The image of the window is set as the render target and cleared. `BeginRenderingForOthers` opens the
  scope and hands over the command buffer; ImGui records its draws. After that the recorder does not know what is bound in the command
  buffer, so it marks everything as not told.
- **Showing a view** (`ImageTextures::Get`). ImGui shows a picture by a texture id. For this backend the id is a **descriptor set** (the
  allocated kind, not the pushed kind of step 6) that names the image and a sampler. One is made for each image that is shown, kept by the
  id of the image, and freed when a frame did not show it (`RemoveUnused`), late, through `Retire`.

This is the one place above `Platform/` where Vulkan names appear: these three files are the border with a library that speaks Vulkan.

**What OpenGL did.** `ImGui_ImplOpenGL3_RenderDrawData`, and the texture's name as the texture id.

**Try.** `VishengineGpuTests --gtest_filter=EditorTest.AnImageMadeAgain*:EditorTest.TheTextureOf*`.

**Check yourself.**

- Why are the views shown with uv from {0, 0} to {1, 1}, when with OpenGL they were flipped? *OpenGL stored a drawn image from its bottom
  row. Here it is stored from its top row (step 8), as pictures are.*
- Why is a descriptor set freed late? *A frame in flight may still draw with it.*

## Step 14. Measuring the GPU: `GpuTimer` (20 minutes)

**Read.** `Platform/Gpu/GpuTimer.cpp` (all). `Core/App/RenderPipeline.cpp`: where `_gpuTimer` is used.

**The idea.** A CPU clock around `Render` measures how long it takes to record the commands. To know how long the GPU takes, the GPU must
write the time itself. A **query pool** is a small array of results on the GPU. `vkCmdWriteTimestamp2` is a command that stores the GPU's
clock into one of them when it is reached. `Begin` records one, `End` records another, and the difference, times the length of a tick
(`timestampPeriod`), is the time between them.

The result exists only when the GPU has run the commands. The timer keeps four measurements in a ring, remembers the serial of each, and
reads one (`vkGetQueryPoolResults`) when its serial is complete. Reading never waits, and the number shown is a few frames old.

**What OpenGL did.** A `GL_TIME_ELAPSED` query, of which only one could be active at a time.

**Check yourself.**

- Why is the query reset outside the rendering scope? *A reset is not a draw, and only draws are allowed inside (step 8). `Begin` ends
  the scope first (`GpuCommands::EndRendering`), and writes in the command buffer of the device (`GpuDevice::GetCommandBuffer`).*

## Step 15. The shaders and the build (40 minutes)

**Read.** The "Shaders" part of the root `CMakeLists.txt`. `Shaders/GlslShaders/Scene/SceneVertex.glsl`, `SceneFragment.glsl` (the shadow
lookup), `Particles/ParticleCarry.glsl`. `Platform/Paths.cpp`: `GetSpirvDirectory`. `Tests/CMakeLists.txt`: the test shaders.

**The idea.** OpenGL takes GLSL text, and the driver compiles it when the program starts. Vulkan takes SPIR-V, a binary form, so the text
is compiled before: here by `glslc`, a tool of the Vulkan SDK, as a step of the build. A shader with an error stops the build, with the
file and the line, and never reaches the GPU.

- One `.spv` for each stage, in `<build>/Spirv/`, copied next to the executables. The build knows which files a shader includes (`glslc`
  writes the list), so changing `Bindings.h` or `Camera.glsl` compiles again what includes them.
- The GLSL is for Vulkan only. Every input and output has a `layout (location = N)`. The vertex shader reads `gl_VertexIndex` and
  `gl_InstanceIndex`. The constants are a `layout (std140, push_constant)` block. `std140` and `std430` are the rules that fix at which
  offset each member of a block is, so that C++ can lay out the same struct.
- The lookup of the shadow map turns y over (`projCoords.y = 1.0 - projCoords.y`): images are stored from their top row.

**What OpenGL did.** `Shader` read the files, resolved `#include` itself, and called `glCompileShader` at start.

**Try.** Put a typo in `SceneVertex.glsl` and build: the build stops at that file.

**Check yourself.**

- Why can a C++ struct be copied straight into a block of a shader? *`std140` or `std430` fixes the offsets of the block, and the struct is
  written with the same members and paddings. A `static_assert` checks the struct, and `ShaderBlockTests` checks the block.*

## Step 16. How it is tested (40 minutes)

**Read.** `Tests/Support/GpuTest.h` and `.cpp`. `Tests/Gpu/GpuDeviceTests.cpp`, `GpuDrawTests.cpp`, `GpuSwapchainTests.cpp`.
`Tests/Unit/ShaderSourceTests.cpp`, `ShaderBlockTests.cpp`, and `Architecture.OnlyThePlatformSpeaksVulkan` in `ArchitectureTests.cpp`.

**The idea.** Two programs. `VishengineUnitTests` needs no GPU. `VishengineGpuTests` makes one `GpuDevice` without a window, shared by
all its tests, with the validation layer on.

- `GpuTest::TearDown` waits for the GPU and fails the test if the log has any message that starts with `Vulkan`. So every GPU test is
  also a test that the layer has nothing to say.
- What the layer cannot see is tested in other ways: results are read back and compared, and `GetStatistics` counts the barriers, the
  layout changes and the rendering scopes that were recorded.
- What decides without calling Vulkan is a class of its own, tested without a GPU: `GpuRetirementQueue`, `SceneDrawables`,
  `CollidingObjects`, `GpuParticleMirror`.
- What can be checked without running is read as text or as bytes: the binding numbers in the GLSL, the offsets in the SPIR-V, and the
  sources of the engine for a Vulkan name above `Platform/`.

One test fails: `GpuPhysicsSystemTest.ARopeThatCollidesWithItselfDoesNotFallIntoItself` (0.7358 where it expects more than 0.8). It failed
with the same number with OpenGL, before the port: its threshold was measured on another GPU.

**Check yourself.**

- A test passes and the layer is silent. What is still not proven? *That shaders see each other's writes through bindings in the right
  order: the layer is blind there. The result and the barrier count are what prove it.*

## What is not here

- **More than one queue, and recording on several threads** (phase 9). Nothing of it is written. The recorder is one, with one command
  buffer and one serial, and the barrier rule is for all buffers at once: each would have to change. It is only worth doing with a
  measurement that asks for it. There is no timing of the OpenGL version against this one, so the port does not claim a speed.
- **Parts of Vulkan that the engine does not use**: descriptor sets that are allocated and kept (the editor's backend does, the engine
  does not), render pass objects, images of several samples, pipelines other than compute and graphics.
- **To read next**: the chapter "Synchronization and Cache Control" of the Vulkan specification, and "Yet another blog explaining Vulkan
  synchronization" by Hans-Kristian Arntzen.
