# Rendering

How the scene becomes an image. The renderer is **GPU-driven**: the engine keeps a copy of the scene on the GPU, and a
compute shader decides there what each view has to draw. The CPU sends what changed and a few commands, however many the
objects are.

## From the scene to the image

An entity is drawn when it has a `Mesh`, a `Material` and a `WorldTransform`. A **view** is an entity with a
`RenderTarget`: the entity that the scene is seen from (a camera or a light), the framebuffer to draw on, and the
**layers** to draw. `RenderTargetFactory` makes them.

`RenderPipeline::Update` draws a frame:

| Step | Code | What it does |
|---|---|---|
| 1 | `FramebufferSystem` | The framebuffers take the size of the panel or window that shows them, and are cleared |
| 2 | `GpuScene::Update` | What changed in the registry goes to the GPU |
| 3 | `ShadowPassSystem` | Draws the depth of the scene as the light that casts shadows sees it |
| 4 | `ScenePassSystem` | Draws the scene with its materials and its lights |
| 5 | `DebugPipeline` | Draws the debug layers over it |
| 6 | `MeshPickSystem` | Finds the mesh in a pixel, when somebody asked |

`Game` then copies its view on the image of the window; the editor shows the views in its panels.

### The scene on the GPU

`GpuScene` follows the registry through its signals. It is made of three parts:

- `SceneInstances`: a buffer with the transform of each entity that is drawn. Only the changed parts are sent;
- `SceneDrawables`: the different pairs of a mesh and a material. Entities with the same pair are drawn together;
- `SceneDrawList`: a draw command for each pair, grouped in a *batch* for each material.

The vertices of all the meshes are in the same few buffers (`MeshStore`), so a batch is one call that draws many
different meshes.

For each view, `Cull` runs `CullInstances.glsl`: it tests the box of each instance against the frustum of the view, and
writes how many instances each command draws. An entity with `HiddenInLayers` is left out of the layers that it names; a
model file sets it in the `extras` of a glTF node: `{"HiddenInLayers": "ShadowCasters"}`.

### Materials, lights and shadows

- A material has a diffuse and a specular color, or a texture for each. A texel that is nearly transparent is not drawn,
  so leaves and fences can be cut out of a texture. A two-sided material shows the back of its triangles too.
- The lighting is Blinn-Phong, with up to 4 directional lights and 16 point lights (`SceneConstants.h`). The others do
  not shine.
- One directional light casts shadows: the first of the scene, or another one when that goes. Its shadow map covers the
  space around the active camera, as far as the light says (`DirectionalLight::ShadowHalfExtent`).

### Picking

To know what is under the cursor, `MeshPicker` draws one pixel of the scene with the number of each instance in place of
its color, and reads it back. It waits for the GPU, so it is done only on a click. What has no mesh, as a light, is
found by the editor in an octree.

## Debug layers

`Debug/` has the code that only helps to look inside the engine. The rest of the engine does not know it: a system
publishes what others may want to know as data (`PhysicsState`, `PhysicsColliders`), and a debug system
reads it and draws. To see something new, publish it, then draw it from there.

- **Lines** (`DebugLines`): anybody adds a line with a color and a duration, and forgets it. `DebugShowFlags` says which
  of the engine's are made: the physics, the ray of a click.
- **Culling view** (`CullingOverlay`): the scene from a second camera, with a green halo around the meshes that the
  first camera draws and a red one around the ones that it leaves out. The colors come from the real culling, run again
  for that camera, not from another test.

A view shows them only if its layers say so (`RenderLayer::DebugLines`, `RenderLayer::DebugFrustumIntersections`).

The profiler (`PROFILE_SCOPE`, `GpuTimer`) measures the steps of the frame, and the editor shows its times. Turn
vertical synchronization off when reading them: otherwise the wait for the display is counted in the first step that
waits for the GPU.

## The GPU layer

`Platform/Gpu/` stands between the engine and Vulkan. Above it nobody names a type of Vulkan: the GPU is asked with the
classes of this folder.

| Class | What it is |
|---|---|
| `GpuDevice` | The GPU, which everything else is made with: it sends the commands, and destroys what is no longer used |
| `GpuCommands` | The recorder of the commands: copy, dispatch, draw, and what they read |
| `GpuBuffer`, `GpuImage` | Memory on the GPU: an array, or a grid of texels |
| `GpuPipeline` | Shaders ready to run, with the fixed state of a draw |
| `GpuSampler` | How a shader reads an image |
| `Framebuffer` | The images that a view is drawn on |
| `GpuSwapchain` | The images of the window |
| `GpuReadRequest` | Reads a buffer back some frames later, without waiting |
| `GpuTimer` | Measures how long the GPU takes |

What the layer does for who uses it:

- **Order.** The commands of the GPU run at the same time unless something keeps them apart. `GpuCommands` knows what
  was written and read, and puts the *barriers*, which make a command wait for another, where they are needed
  (`GpuBufferHazards`, `GpuImageLayouts`).
- **Life.** The CPU records a frame while the GPU still draws the one before: two frames are *in flight*. What is
  destroyed is kept until the GPU has finished the commands that may use it (`GpuRetirementQueue`). Each group of
  commands sent has a number, the *serial*, which says when that is.
- **Memory.** What goes to the GPU is first written in memory that both can reach (`GpuStagingMemory`), and copied from
  there.
- **State.** What is bound stays bound until something else takes its place, also in the next frame. A pass sets
  everything that it needs, and does not count on the one before.

Reading from the GPU makes the CPU wait for it (`GpuBuffer::Read`). For what is read in every frame use
`GpuReadRequest`.

`GpuDevice` and `GpuCommands` are made of parts with one job each, whose headers say what they do. Two helpers are worth
knowing before writing Vulkan code there: `VulkanHandles.h`, whose `Unique` owns a handle and destroys it, and
`VulkanCalls.h`, which makes an object and checks that it worked.

**Coordinates.** In the space of a camera y goes up and the depth goes from 0 to 1. Images are stored from their top
row.

**What the GPU must have**: Vulkan 1.3 with dynamic rendering, synchronization2 and timeline semaphores, push
descriptors, and indirect draws with several commands. `VulkanDevice.cpp` has the list, and picks the GPU.

### Validation

The validation layer of Vulkan checks every call, and what it says goes in the log. It is on in Debug and off in
Release; `VISHENGINE_VULKAN_VALIDATION` set to `1` or `0` decides instead. The GPU tests fail when it says anything.

It does not see the buffers that shaders write. A missing barrier between two dispatches gives no message, only wrong
results: test the result.

## Shaders

The GLSL is in `Shaders/GlslShaders/`, a folder for each subject. `glslc` compiles it when the engine is built, and the
programs load the result from the folder `Spirv/` beside them. The name says what a shader draws, then its stage:
`SceneVertex`, `SceneFragment`.

- **The numbers of the resources** are constants of `Common/Bindings.h`, which the shaders and C++ both include. Each
  kind has its range: storage buffers, uniform blocks, samplers.
- **Constants for both languages** are in headers written as C++, which GLSL reads through `Common/CppWords.h`.
- **Values that change at every dispatch or draw** are push constants, a struct of 128 bytes at most
  (`GpuCommands::SetPushConstants`). The C++ struct has the same layout as the block of the shader, and a test compares
  them.

To add a shader: write it in the folder of its subject, add it to the list of the stages in the root `CMakeLists.txt`,
give its resources a number in `Bindings.h`, and make its pipeline (`RenderShaders` has the ones that draw).

## Limits

- One light casts shadows, in one map of 1024 x 1024 texels.
- The shadows do not read the textures: what is cut out of a texture casts the shadow of its whole triangles.
- Transparency is all or nothing: there is no blending of the surfaces.
- There is one queue: compute work does not run beside the drawing, and the commands are recorded in one thread.
