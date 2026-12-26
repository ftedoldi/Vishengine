---
name: gpu-and-shaders
description: The GPU decisions of Vishengine and their reasons. Load it when writing or reviewing Vulkan code, shaders, buffers, images, pipelines, barriers, render passes, compute dispatches, or anything that reads data back from the GPU.
---

# GPU and shaders in Vishengine: what was decided

This is a record of decisions and of their reasons. It names nothing of our code on purpose. How the GPU layer is made and used is in the rendering document of the docs folder: when the layer changes, it is updated too.

## The shape

- **Vulkan 1.3 only.** OpenGL is gone and does not come back: no second backend, no `#ifdef` for one.
- **One folder speaks Vulkan.** Above it the GPU is asked with the types of the engine. The only border is the part of the editor that feeds the backend of its interface library. Headers include what they need, also of Vulkan: only the names stay out.
- **The recorder looks like OpenGL on purpose**: it remembers the pipeline, the bindings and the target, and they stay until changed. It let the engine be ported without redesigning it. It was reviewed twice and kept: do not propose to replace it.
- **The device owns the life of things** (the command buffer from its beginning to its reuse, the staging memory, what waits to be destroyed), and the recorder only records. One object with two owners was the source of every "only this class may call it".
- Both are made of small parts held by value, that do not know each other. The parts that decide without calling Vulkan have tests without a GPU.
- No friends and no pimpl. What another object asks of the recorder is an ordinary command, harmless for anyone to call.

## Objects and their life

- A handle has an owner that destroys it, from the shared utilities: no class writes a destructor only for a handle.
- **What recorded commands may still use is not destroyed but retired**, and goes when the GPU has passed it. Two frames are in flight.
- A handle can come back after its object is destroyed: what is remembered about an object is remembered by a number that never comes back.
- A buffer that grows stays the same object, so what is bound to it stays bound. New storage only when the size changes.
- Const on a buffer or an image is about its storage, not about what it holds.

## Order and waiting

- **Barriers are made by the recorder when they are needed**, not by who draws. For buffers it does not tell one from another: it waits a little more than it must, and it is simple. Knowing them one by one is only worth it with a measurement that asks for it.
- What was written or read stays known across frames: submission order alone orders nothing.
- A render scope is begun by the first draw and ended by what cannot be inside it. A clear waits for the first draw, so that they are one scope.
- **Nothing is sent to the GPU until the frame ends or somebody waits.** A test that waits for a result must submit.
- **The CPU reads the GPU in two ways only**: one that waits, for what is not asked at every frame, and one that asks now and takes the answer some frames later. Nothing in the frame may wait.
- Staging memory is bounded and given back.

## Bindings and data

- **Every resource of a shader has one number, written once** in a file that the shaders and C++ both include. No literal number in a shader, no copy of it in C++. Within one pipeline no number is used twice. The same goes for the size of a workgroup, and for every constant that a shader and C++ must agree on: a copy checked by an assertion only checks its own side.
- All pipelines share one layout, and what is not bound holds a harmless placeholder.
- What many draws or shaders read (camera, lights, materials) is in buffers. What one draw or dispatch alone reads is in push constants, within the 128 bytes that every device gives.
- A struct that C++ and a shader share has its layout checked when compiling, and the offsets checked by a test. A bool in it is an integer.
- What two shaders must do the same way is in a file that both include.
- Shaders are compiled when the engine is built, never at run time.

## Conventions

- Depth goes from 0 to 1, reversed: 1 is the nearest, so that floats tell apart what is far. Everywhere, shadow maps too, with one place that makes projections and one name for each end. y is up. Images are stored from their top row, so nothing is flipped when it is read or shown.
- A library that is given a projection may know only depths that grow with the distance, and say nothing when they do not: the one place that calls it gives it such a projection.
- What the GPU must be able to do is checked at the start, with a clear message, not discovered at the first draw.
- The instances are culled on the GPU and drawn indirectly, one call for each batch: the CPU does not decide object by object.
- **What is opaque is drawn twice: the depths first, then the light** only where the depth is the one that is there. By itself this costs more than it saves. It stays because what needs the depths before the light stands on it.
- **What is hidden is found in two phases, on the GPU, in the same frame**: what was visible in the last frame is drawn, then everything is tested against the depths that are there. The last frame only guesses, so nothing appears late. Do not replace it with the depths of the last frame alone.
- **Not for the shadow maps**: tried, right, and slower in every real view. And not with few instances. The switch to turn it off stays, to compare.
- **The sky is one light with one meaning**: how much comes from each direction, without the sun, which is a light of its own. Every kind of sky answers that in one function, and leaves the same two things: a small cube map, and nine numbers of spherical harmonics for the ambient light. Who uses the light of the sky never knows what kind it is. No other light has an ambient light.
- **The fog is computed where a surface is lit**, not over the finished image: glass and edges get their own part. Its color is the one of the sky behind, not one to choose.
- Nothing under a roof is darker for it yet. No number to hide that: the true answer comes later, in the one function that gives the ambient light.
- The finished image has a noise smaller than a step of its 8 bits, or a sky has bands. A color that is a step must stay as it is: the tests count on it.
- The box of a mesh that the GPU deforms is written by the shader that deforms it, and read in the same frame. The CPU never waits for it.
- One pipeline does for one-sided and two-sided surfaces; which side is culled is dynamic.

## Checking

- The validation layer is on in debug, off in release unless asked for, and **a GPU test fails if the layer says anything**.
- The layer does not see buffers that shaders reach through push descriptors: a missing barrier there gives no message. Test the result, and count the barriers.
- Another GPU gives other last digits, and what a pile of particles does is not the same at every run: test what must hold, not where each thing is.
- OpenGL and Vulkan were never timed against each other: do not claim a speed.

## Not done, on purpose

Asynchronous compute, transfer queues and frames recorded on several threads. It is weeks of work, and only worth it with a measurement that asks for it: do not propose it again without one.
