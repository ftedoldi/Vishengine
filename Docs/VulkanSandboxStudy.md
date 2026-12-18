# Study plan: the Vulkan sandbox

A reading path through `Sandbox/Vulkan` (target `VulkanSandbox`, about 1,500 lines), from `main.cpp` down. It is written for the
person who wants to understand the code before the port to Vulkan goes on (`Docs/Vulkan.md`, phases 1 to 9). Line numbers are the ones
of commit `09b3dbd`: they move when the code does, the function names do not.

How to work: about 4 sessions of 1.5 hours. Each step has what to read, what OpenGL did in its place, one thing to try, and questions to
answer without looking. Run the program between steps; the console shows the log, and every message that starts with `[error]` or
`[warning] Vulkan:` comes from the validation layer. The one about the registry (`windows_read_data_files_in_registry`) is expected.

Run it from CLion (target `VulkanSandbox`), or from a shell with the compiler on the PATH:

    cmake --build build/debug --target VulkanSandbox
    build/debug/Sandbox/VulkanSandbox.exe

Where the explanations come from (named, not homework): vulkan-tutorial.com (the first chapters), vkguide.dev (Vulkan 1.3 with dynamic
rendering, the style used here), "Vulkan in 30 minutes" by Baldur Karlsson, the Khronos wiki page "Synchronization Examples", and the
blog post "Yet another blog explaining Vulkan synchronization" by Hans-Kristian Arntzen.

## Words used everywhere

- **GPU, CPU, driver**: the GPU runs the shaders; the CPU runs the program and tells the GPU what to do; the driver is the software of the
  GPU maker that turns those calls into GPU instructions.
- **Command buffer**: a list of commands (draw, dispatch, copy, barrier) that the CPU records and the GPU runs later, when it is sent to a queue.
- **Queue**: where command buffers are sent. A queue family is a group of queues with the same abilities (graphics, compute, transfer).
- **Handle**: a value that names an object that the driver owns (`VkDevice`, `VkBuffer`...). OpenGL has the same with `GLuint` names.
- **Create info struct**: the parameters of a `vkCreate...` call, in one struct. It starts with `sType` (which struct it is) and `pNext` (a
  chain of structs that extend it).
- **Validation layer**: a library between the program and the driver that checks every call. The driver itself checks almost nothing.
- **Fence, semaphore, barrier**: the three ways to order work. A fence tells the CPU that the GPU is done; a semaphore orders work between
  queues and the presentation; a barrier orders commands inside a queue and moves an image or a buffer to its next use.

## Step 1. `main.cpp` (30 minutes)

Read: `Run` (`main.cpp:34-72`) and `main` (`:76-87`).

What it shows: the shape of the whole program. A window without an OpenGL context (`:45`), then three objects made in this order: `Context`
(`:51`), `Swapchain` (`:52`), `Renderer` (`:53`), and a loop (`:55-71`) that draws a frame and makes the swapchain again when the window
changes size.

OpenGL did instead: `Window::Window` (`Core/Window.cpp:51-131`) made the window and the context in one go, and `glfwSwapBuffers`
(`Core/Window.cpp:152`) showed the frame.

Try: put a `Log::Info` at the start of `~Renderer`, `~Swapchain` and `~Context`, rebuild, and close the window: the objects are
destroyed in the reverse order of their making, and that order is not a choice (the surface cannot outlive the window, the device
cannot be destroyed before what it made).

Check yourself: why is the `Context` made first? What decides, at `:68`, that the swapchain is made again? What does `glfwTerminate` at
`:85` have to wait for?

## Step 2. `Context.cpp`: from nothing to a queue (45 minutes)

Read: the constructor (`Context.cpp:244-269`) first, as a list of steps. Then, in this order: `CreateInstance` (`:59`), `CreateMessenger`
(`:106`), `CreateSurface` (`:121`), `ChoosePhysicalDevice` (`:180`), `CreateDevice` (`:213`).

What it shows: Vulkan makes you say, one step at a time, what OpenGL did inside the context: the link with the driver (instance), the
checks (layer and messenger), where to draw (surface), which GPU (physical device), what to ask of it (features and extensions), and
the connection to it (device and queue).

OpenGL did instead: `Core/Window.cpp:56-58` (version) and `:78-103` (context and debug output): the driver chose the GPU, the queue and the
features.

Try: take `.dynamicRendering = VK_TRUE` out of `CreateDevice` (`:226`) and run: the validation layer should say what is wrong when the
first frame is recorded. Put it back. Then read the list of GPUs and queue families that the program prints: which family is the compute-only one?

Check yourself: what is the difference between a physical device and a device? Why is the surface made before the GPU is chosen? Why is a
function that returns a list called twice?

## Step 3. `Swapchain.cpp`: the images that are shown (40 minutes)

Read: `Swapchain::_create` (`Swapchain.cpp:142`), `Recreate` (`:100`), then the constants at the top (`:18`, `:21`, `:24`).

What it shows: the images of the window belong to the window system. The program asks for some (format, size, how many, how they are shown),
takes one (acquire), draws on it and gives it back (present). When the window changes size, all of them are made again.

OpenGL did instead: the default framebuffer, resized by the system (`Core/Window.cpp:194-203` only stores the new size), and
`glfwSwapInterval(1)` (`Core/Window.cpp:98`) for the vsync.

Try: change `PresentMode` (`:18`) to `VK_PRESENT_MODE_IMMEDIATE_KHR` and run: the frames are no longer paced by the display. Then to
`MAILBOX`. The present modes that the GPU supports are in the log.

Check yourself: why `UNORM` and not `SRGB` (hint: `Docs/Vulkan.md`, Phase 0b)? What is `oldSwapchain` (`:178`) for? Why does a minimized window
need a special case?

## Step 4. Shaders and `GraphicsPipeline.cpp` (40 minutes)

Read: `Shaders/Triangle.vert`, `Triangle.frag`, then `CreateGraphicsPipeline` (`GraphicsPipeline.cpp:21-95`) and `CreateShaderModule`
(`ShaderModule.cpp:33`). In `Sandbox/Vulkan/CMakeLists.txt`, the `foreach` that compiles the shaders with `glslc`.

What it shows: a pipeline is the shaders and all the state of a draw as one object, made once. Shaders are compiled to SPIR-V when the
program is built, not when it runs.

OpenGL did instead: `glEnable` and the like before each draw (`Core/Window.cpp:105-109`), and a program built from GLSL text at run time
(`Shaders/Shader.cpp`).

Try: change `.cullMode` or `.frontFace` (`:42-43`) and see the triangle disappear; change the colors in `Triangle.frag`; rebuild.

Check yourself: which states are fixed in the pipeline and which are "dynamic" (set while recording)? Why is the viewport height negative
(`Renderer.cpp`, search `viewport`)?

## Step 5. `Renderer.cpp`: a frame (60 minutes)

Read: `Draw` (`Renderer.cpp:124-191`), then `_record` (`:193-291`), and the `Frame` struct (`Renderer.h`, search `struct Frame`).

What it shows: one frame is, in order: wait for the fence of the slot, acquire an image, record the commands, submit them, present. Two
slots (`FramesInFlight`, `Renderer.h:50`) let the CPU record frame N+1 while the GPU runs frame N.

OpenGL did instead: each `gl` call was recorded and sent by the driver as it was made, and the driver waited by itself where needed.

Try: set `FramesInFlight` to 1 and then 2, with `PresentMode` IMMEDIATE, and print the number of frames drawn each second from `main.cpp`
(a counter and `glfwGetTime`). Is there a difference for a triangle? Why (or why not)?

Check yourself: draw on paper the timeline of three frames: what the CPU does, what the GPU does, and which fence or semaphore links each
arrow. Why is the "drawing done" semaphore one for each image of the swapchain and the "image ready" one for each frame?

## Step 6. Compute, a buffer and descriptors (60 minutes)

Read: `Shaders/Corners.comp`, `Buffer.cpp` (all), `CreateDescriptorSetLayout` (`Renderer.cpp:19`), `_pushCorners` (`:293`), and the part of
`_record` from `:206` to `:226`.

What it shows: a buffer is two objects (the buffer and its memory); a shader receives it through a descriptor, here pushed in the command
buffer; the values of a dispatch are push constants; and a barrier says that what one shader writes is read by the next only after that.

OpenGL did instead: `GlBuffer` (`Platform/GlBuffer.cpp:29`), `glBindBufferBase`, `Shader::SetPushConstants`, and `glDispatchCompute` followed by
`glMemoryBarrier` (`Physics/Gpu/GpuParticleShaders.cpp:14-15`).

Try: change the speed or the radius in `Corners.comp`. Then take the barrier at `:221` out and run: the layer does not complain (see
`Docs/Vulkan.md`), the picture may still be right on this GPU, and it is still wrong by the rules. Put it back.

Check yourself: what do the two barriers at `:206` and `:221` protect against? Why is the second one needed with two frames in flight?
What would change if each frame had a buffer of its own?

## Step 7. Synchronization on its own (60 minutes, the hard part)

Read, outside the code: the Khronos wiki "Synchronization Examples" and the blog post of Arntzen (named above). Then look again at
`Transition` (`Renderer.cpp:40`) and the two calls at `:230` and `:280`.

What to take: every barrier names what must be finished (a stage and an access) before what may start (a stage and an access). A layout
change is also a write. "No error from the layer" is not a proof: the layer found two real bugs here (`Docs/Vulkan.md`, session 5) and
missed a removed barrier.

Check yourself: why is the destination stage of the last transition `ALL_COMMANDS`? What does a semaphore give that a barrier does not?

## Step 8. What the sandbox does not show, and where it goes (30 minutes)

| Sandbox piece | Engine, in the plan (`ClaudeNotes/VulkanMigration.md`) | OpenGL today |
|---|---|---|
| `Context` | `GpuDevice`, phase 1 | the context of `Window` |
| `Swapchain` | the window part of phase 1 | `glfwSwapBuffers`, `glfwSwapInterval` |
| `Buffer` | `GpuBuffer` with VMA, phase 2 | `Platform/GlBuffer` |
| `GraphicsPipeline`, `ComputePipeline` | `Shader`, phase 3 | `Shaders/Shader.cpp` |
| `Renderer`, barriers | the passes, phase 4 | `RenderPipeline`, `glMemoryBarrier` |
| compute and barriers between dispatches | GPU physics, phase 5 | `Physics/Gpu/*` |

Not in the sandbox yet, each one a session of its own later: a memory allocator (VMA) and uploads through a staging buffer; images and
textures; a depth buffer; many descriptor sets grouped by how often they change; deferred destruction of resources still in use (the
case of `GpuParticleBuffers::Grow`); several queues and async compute; timeline semaphores.

When the steps are done, the next piece of work is phase 1 of the plan: `GpuDevice`, in the engine.
