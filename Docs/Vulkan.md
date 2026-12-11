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
