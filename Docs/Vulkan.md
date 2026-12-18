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
  (made by the first call) and binds it to `VE::PushConstants::Binding`; the shader declares
  `layout (std140, binding = 3) uniform PushConstants { ... }`. In Vulkan the same call will record `vkCmdPushConstants`, and only the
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
- With this, the only loose uniform left is the sampler `screenTexture` of `ScreenFragmentShader.glsl`, which has no binding yet
  (phase 0.4).
