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
