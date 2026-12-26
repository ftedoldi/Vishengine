# Rendering

How the scene becomes an image. The renderer is **GPU-driven**: the engine keeps a copy of the scene on the GPU, and a
compute shader decides there what each view has to draw. The CPU sends what changed and a few commands, however many the
objects are.

## From the scene to the image

An entity is drawn when it has a `Mesh`, a `Material` and a `WorldTransform`. A **view** is an entity with a
`View`: the entity that the scene is seen from (a camera or a light), the framebuffer to draw on, and the **layers** to
draw. `ViewFactory` makes them.

`RenderPipeline::Update` draws a frame:

| Step | Code | What it does |
|---|---|---|
| 1 | `FramebufferSystem` | The framebuffers take the size of the panel or window that shows them, and are cleared |
| 2 | `GpuScene::Update` | What changed in the registry goes to the GPU |
| 3 | `ShadowPassSystem` | Draws the depth of the scene as the light that casts shadows sees it |
| 4 | `DepthPrepassSystem` | Draws the depths and the normals of the scene, without its light |
| 5 | `SkySystem` | Finds the light that comes from the sky, when it changed |
| 6 | `ScenePassSystem` | Draws the scene with its materials and its lights, and the sky behind: the result is light, not colors yet |
| 7 | `ToneMappingSystem` | Makes the image that is shown from the light, with smooth edges |
| 8 | `DebugPipeline` | Draws the debug layers over the image |
| 9 | `MeshPickSystem` | Finds the mesh in a pixel, when somebody asked |

`Game` then copies its view on the image of the window; the editor shows the views in its panels.

### The scene on the GPU

`GpuScene` follows the registry through its signals. It is made of five parts:

- `SceneInstances`: a buffer with the transform of each entity that is drawn. Only the changed parts are sent;
- `SceneInstancedMeshes`: the instances that are no entities, in the same buffer after the others. The resource
  `InstancedMeshes` lists them in every frame; their positions can be on the GPU, where a shader (`WriteInstances.glsl`)
  makes instances of them. From there on they are culled, drawn and picked as anything else;
- `SceneDrawables`: the different pairs of a mesh and a material. Entities with the same pair are drawn together;
- `SceneDrawList`: a draw command for each pair, grouped in a *batch* for each material;
- `SceneViews`: what the culling found for each view. A view that is shown in a framebuffer keeps what it has from a frame to
  the next.

The vertices of all the meshes are in the same few buffers (`MeshStore`), so a batch is one call that draws many
different meshes. The box that holds each mesh is beside them. A compute shader can move the vertices of a mesh, as for the
cloths that are effects: it does it before every pass, and writes the box too, so that the mesh is culled where it is now.

For each view, `CullInstances.glsl` tests the box of each instance against the frustum of the view, and writes how many
instances each command draws. An entity with `HiddenInLayers` is left out of the layers that it names; a
model file sets it in the `extras` of a glTF node: `{"HiddenInLayers": "ShadowCasters"}`.

### What is hidden

In a city most of what is in front of the camera is behind something else. Drawing it costs as much as drawing what is seen, so
it is found and left out (**occlusion culling**), in two phases, inside the depth prepass:

1. **Early**: what was visible in the last frame, and is still in the frustum, is drawn. It is a good guess of what hides the
   rest.
2. The depths that are there now become a **depth pyramid** (`DepthPyramids`): an image at many sizes, where each texel has the
   *farthest* depth of all that is under it.
3. **Late**: `CullInstances.glsl` takes the box of every instance in the frustum, and the few texels of the pyramid that it
   covers at the size where they are few. If it is further than all of them, it is hidden. The others are visible, and the ones
   that were not drawn yet are drawn now.

So nothing ever appears late: the first phase only guesses, and the second one checks everything with the depths of the same
frame. When the camera jumps somewhere else the guess is wrong, and that frame only costs more. `SceneViews` keeps for each view
which instances were visible, and `ScenePassSystem` lights what the prepass drew.

Glass hides nothing, and is left out as anything else. A box around the camera is never hidden. With few instances the search
would cost more than it saves, and is not done. `CullingSettings` turns it off, to compare.

### Materials and lights

- A material has a diffuse and a specular color, or a texture for each. When a material is *masked*
  (`MaterialAsset::IsMasked`), a texel that is nearly transparent is not drawn: so leaves and fences are cut out of a
  texture. A two-sided material shows the back of its triangles too.
- The lighting is Blinn-Phong, with up to 4 directional lights and 16 point lights (`SceneConstants.h`). The others do
  not shine. A point light with a `LightCone` is a spot light: it shines only around the -Z of its entity.
- One directional light casts shadows: the first of the scene, or another one when that goes. It shines also when there are
  too many lights.

### The sky

A scene has one sky (`SkySettings`, saved with it), and the sky does two things: it is what is seen where nothing else is, and
it is a light that comes from all around. The other lights have no ambient light of their own.

`SkyKind::Color` sends the same light from everywhere. `SkyKind::Atmosphere` is the air of the Earth lit by the sun, which is
the directional light that casts the shadows: turn it, and it is noon, sunset or night. The air sends the blue of the light
around more than the red, so the sky is blue, and the sun is red when its light comes through a lot of air. `Haze` is how much
dust there is. The light of the sun on the scene changes with it: its color is the one that it has when it is overhead.

What the sky is made of is known in one place, `FindSkyRadiance` in `Sky/SkyRadiance.glsl`: *how much light comes from a
direction*. For an atmosphere it reads the last of three small tables (`AtmosphereTables`), which compute shaders make one from
the other: how much light is left after a way through the air, the light that was scattered more than once, and the light that
comes from each direction to somebody near the ground.

`Sky` keeps on the GPU what is made from it, and who uses the light of the sky reads only that:

- the **environment map**, a small cube map with the light from each direction;
- the **irradiance**, how much light a surface takes from all of them together. It changes so slowly with the direction that the
  surface faces that nine numbers for each color hold it (*spherical harmonics*), and a shader finds it with a short
  polynomial (`Sky/Irradiance.glsl`).

Both are made again only when the sky changes. A new kind of sky is a new answer of `FindSkyRadiance`: nothing else changes.

The sky is drawn after the opaque surfaces and before the blended ones, where the depth is still the farthest, then the disk of
the sun over it. The disk is not in the environment map: its light is the one of the directional light, and would count twice. A
view shows the sky only with `RenderLayer::Sky`, and is lit by it all the same.

The light of the sky reaches every surface, also in a closed room: nothing says yet what a roof hides.

### Fog

`FogSettings` says how thick the fog is at a height, and how fast it thins out above. How much light is left after a way through
such a fog has an exact formula (`Sky/Fog.glsl`), so nothing is added up step by step.

What the fog takes away it gives back with the color of the sky behind it, from the environment map: far things melt into the
horizon, and the fog is bright around the sun. Seen from above it has the mean of all the light around. There is no color to
choose: it changes with the sky.

It is computed in the shader that lights each surface, not over the finished image: so each of several sheets of glass has the fog
that is in front of it, and the edges stay smooth. The sky and the sun have fog in front of them too.

The fog does not know what is in the shadow: there are no shafts of light.

### Depth

The *depth* of a pixel says how far what is there is, for the GPU to know what hides what. It is not a distance: a perspective
makes it `near / distance`, and it is **reversed**, 1 for the nearest and 0 for the farthest. A float is finer near 0, where
the far distances would otherwise all be squeezed together near 1: this way a millimeter is still a difference at the other end
of a city.

Every projection is made by `ProjectionUtils`, and the two ends have a name for C++ and for the shaders in
`Common/DepthRange.h`. What reads depths uses those names: the nearer of two is the **larger**.

### The depths first

What is opaque or masked is drawn twice. The **depth prepass** (`DepthPrepassSystem`) writes only how far each surface is and
where it faces, its *normal*. Then `ScenePassSystem` draws the same surfaces again and lights only the ones whose depth is
the one that is there: what is hidden is never lit, and the light can use what is known of the whole view.

The two passes must find the same depths to the last bit, or the surfaces would have holes. So their vertex shaders call the same
function (`ToClip` in `Common/Camera.glsl`) and declare the result `invariant`. What is masked is cut out in both: a surface
behind it, as a wall with shutters on it, may have the same depth.

### Transparency

A material that is *blended* (`MaterialAsset::IsBlended`) lets what is behind be seen, as much as its alpha says. Drawn as they
come, two such surfaces would have the right color only if the farther came first, and nobody orders the instances: the GPU
finds them. So `ScenePassSystem` draws them after the rest, and in a way that has no order:

- each surface adds its light to an image, times its alpha and a *weight* that is larger the nearer it is, and the weights
  add up in another (`SceneBlendedFragment.glsl`);
- the sum divided by the weights is the color of all of them together, which is put over the rest
  (`CompositeBlendedFragment.glsl`). How much of what is behind is left is the product of what each leaves, and is exact. The
  color is not: it is a mean where the nearer ones count more.

They cast no shadow. Many models ask to blend whatever has a texture with an alpha: the loader does it only if a good part of
the texture is translucent (`Texture::GetAlpha`). The others are cut out, which hides better and costs less.

### Shadows

A **shadow map** is the scene seen from the light, of which only the depths are kept. A point is in the shadow when the map
has something nearer to the light on the same line.

One map for everything would be too coarse near the camera, where a texel of it covers many pixels. So what the camera
sees, up to `DirectionalLight::ShadowRange`, is divided in four parts from near to far, the **cascades**, and each has a map
of its own of the same size: the first covers a few meters with texels of some millimeters, the last one everything.

- `ShadowCascadeSystem` fits the maps to the active camera in every frame. Each covers the sphere around its part of the
  view, so its size does not change when the camera turns, and moves by whole texels: otherwise the edges of the shadows
  would tremble at every movement.
- `ShadowPassSystem` draws them. What is masked, as leaves, is drawn with the texture, so that the light passes
  where it is cut out. What stands between the sun and the view casts its shadow also when the camera does not see it.
- `Scene/Shadows.glsl` reads them. It takes the finest map that has the point, and passes to the next one little by little
  near its border. It averages 5 x 5 texels, which gives a soft edge, and moves the point a little out of its surface first:
  otherwise, where a texel is larger than a pixel, a surface would cast a shadow on itself.

The less the range is, the finer all the shadows are.

### From light to image

Twice the light is not twice the number that a display is given: displays want their colors *encoded* (sRGB), with more
numbers for the dark ones. Light can only be added and multiplied when it is not encoded, that is *linear*. So:

- **What comes in is decoded.** The GPU does it when a shader reads a texture of colors. A texture that has no colors, as
  a normal map, is loaded as `TextureContent::Data`, and read as it is. The colors of a light in the inspector are as they
  look, and `VE::Scene::FindLights` decodes them. The colors of a material are linear already, as in a glTF file.
- **The scene is drawn as light**, in an image of 16-bit floats that has no upper limit: a light with an `Intensity` of 10
  is ten times as bright.
- **`ToneMappingSystem` makes the image.** It multiplies the light by the exposure, brings what is too bright into what a
  display can show, and encodes the result. An image has 256 steps for each color, and a slow gradient would show them as
  bands: a noise smaller than a step mixes the two nearest ones (*dithering*).

`ImageSettings`, in the *Scene Settings* of the editor, has the exposure and the curve. `ToneMapping::Neutral` leaves the
colors as they are up to 80% of white, and rolls off the brighter ones without changing their hue. `ToneMapping::None`
cuts them. The debug layers are drawn after it, so their colors never change.

### Smooth edges

A pixel with one color is all inside a shape or all outside, so an edge is a row of steps, which crawl when the camera
moves. So the scene is drawn with four **samples** in each pixel (multisampling): each keeps what covers it, while the
light is still computed once for each surface in a pixel.

- The renderer keeps a `SceneTarget` for each view: the light, the depths and the normals of the scene, with four samples.
  The framebuffer of the view only has what is shown.
- `ToneMappingSystem` makes one pixel of the four samples. It finds what each sample *shows* and then takes the mean: a mean
  of the light would be as bright as the brightest sample, and beside a lamp the steps would be back.
- What a texture cuts out has no edge that the GPU knows. Its alpha says how many of the samples are drawn
  (`DepthPrepassMaskedFragment.glsl`).
- The debug layers are drawn over the image, with one sample.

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
  first camera draws and a red one around the ones that it leaves out, because they are out of its view or hidden. The colors
  come from what the culling of that camera found in the frame, not from another test. A switch in its panel draws the hidden ones
  too.

A view shows them only if its layers say so (`RenderLayer::DebugLines`, `RenderLayer::Culling`).

The profiler measures the steps of the frame, on the CPU (`PROFILE_SCOPE`) and on the GPU (`GpuProfiler`), and the editor
shows its times. Turn vertical synchronization off when reading them: otherwise the wait for the display is counted in
the first step that waits for the GPU.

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
| `GpuProfiler`, `GpuTimer` | Measure how long the GPU takes for each part of a frame |

What the layer does for who uses it:

- **Order.** The commands of the GPU run at the same time unless something keeps them apart. `GpuCommands` knows what
  was written and read, and puts the *barriers*, which make a command wait for another, where they are needed
  (`GpuMemoryHazards`, `GpuImageLayouts`).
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

**Coordinates.** In clip space y goes up and the depth goes from 0 to 1, where 1 is the nearest. Images are stored from their
top row.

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
  kind has its range: storage buffers, uniform blocks, samplers (of colors, of cube maps, of depths), images that a
  compute shader writes.
- **Constants for both languages** are in headers written as C++, which GLSL reads through `Common/CppWords.h`.
- **Values that change at every dispatch or draw** are push constants, a struct of 128 bytes at most
  (`GpuCommands::SetPushConstants`). The C++ struct has the same layout as the block of the shader, and a test compares
  them.

To add a shader: write it in the folder of its subject, add it to the list of the stages in the root `CMakeLists.txt`,
give its resources a number in `Bindings.h`, and make its pipeline (`PipelineSet` has the ones that draw).

## Limits

- One light casts shadows, and only a directional one. Point and spot lights cast none.
- The edge of a shadow is as soft near what casts it as far from it.
- The shadow maps are often the largest cost of a dense scene: most of it is filling the nearest one, whatever is in it.
  Halving `VE::Scene::ShadowMapSize` makes them faster, and coarser.
- What is hidden is looked for in the views of the cameras, not in the shadow maps: in a city the search costs more there than
  what it leaves out. `RenderPasses::DrawVisibleDepths` works for them too, and it pays where many small things are piled up.
- The color of several blended surfaces in the same pixel is a mean, not what each would let through: it is wrong the most
  for surfaces of different colors that are solid, or close to each other. Nothing refracts.
- The images with four samples take four times the memory, for each view and as large as it is. Their time is small.
- Drawing the depths first costs a second run through the triangles. It is won back only where the light of a pixel is
  expensive and many surfaces lie one behind the other. Of two surfaces with exactly the same depth the last one is seen.
- There is one queue: compute work does not run beside the drawing, and the commands are recorded in one thread.

## Sources

- T. Akenine-Möller and others, *Real-Time Rendering*, 4th edition, 2018: multisampling (5.4.2), display encoding
  (5.6), alpha to coverage (6.6), shadow maps and cascades (7.4), filtering them (7.5), tone mapping (8.2.2), drawing the
  depths first (18.4.5), what is hidden (19.7.2), light from the environment (10.4 to 10.6), noise against bands (23.6).
- M. McGuire and L. Bavoil, [*Weighted Blended Order-Independent Transparency*](https://jcgt.org/published/0002/02/09/), 2013:
  the transparency, and its weight (equation 8).
- U. Haar and S. Aaltonen, [*GPU-Driven Rendering
  Pipelines*](https://advances.realtimerendering.com/s2015/aaltonenhaar_siggraph2015_combined_final_footer_220dpi.pdf), 2015:
  the two phases. A. Kapoulkine, [niagara](https://github.com/zeux/niagara): keeping what was visible for each instance.
- M. Pettineo, [*A Sampling of Shadow Techniques*](https://therealmjp.github.io/posts/shadow-maps/), 2013, and its sample:
  cascades that do not tremble, moving the point along the normal.
- R. Ramamoorthi and P. Hanrahan, [*An Efficient Representation for Irradiance Environment
  Maps*](https://cseweb.ucsd.edu/~ravir/papers/envmap/envmap.pdf), 2001: the nine numbers of the light of the sky.
- S. Hillaire, [*A Scalable and Production Ready Sky and Atmosphere Rendering
  Technique*](https://sebh.github.io/publications/egsr2020.pdf), 2020: the air, and its tables.
- I. Quilez, [*Better Fog*](https://iquilezles.org/articles/fog/), after C. Wenzel: the fog that thins out with the height. RTR,
  14.2.1.
- N. Reed, [*Depth Precision Visualized*](https://www.reedbeta.com/blog/depth-precision-visualized/), 2015: the reversed depth.
- I. Castaño, [*Shadow Mapping Summary*](https://www.ludicon.com/castano/blog/articles/shadow-mapping-summary-part-1/), 2013:
  the filter.
- Khronos Group, [*PBR Neutral Tone Mapper*](https://github.com/KhronosGroup/ToneMapping), 2024: the curve. Its offset in
  the dark colors is left out: it is for the reflections of physically based materials, which are not here.
