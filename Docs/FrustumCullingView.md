# Frustum culling view

The layer `DebugFrustumIntersections` shows, from a camera outside, what another camera culls: each mesh is drawn as usual,
with a see-through color over it and a soft halo around it, green (`VE::Culling::KeptColor`) if the frustum of the
`ShownCullingViewpoint` of its `DebugView` keeps it, red (`CulledColor`) if it culls it. `DebugFramebufferPanel` shows the culling of the editor
camera this way. The look is the one of a culling demo that the user wanted to show in a video.

## The colors come from the culling itself

`CullingOverlay` draws the meshes once more, into a mask of its own, in two passes:

1. the meshes that the culling compute shader keeps for the shown frustum, in green;
2. every mesh that the target sees (culled by its own viewpoint), in red.

A kept mesh is drawn twice at the same depth, by the same pipeline with the same inputs, and the first one stays, because the
pipelines of the engine draw only what is nearer (`VK_COMPARE_OP_LESS`); a mesh in front of it still covers it. With OpenGL the
order was the opposite, red and then green with `GL_LEQUAL`: the image is the same, and no pipeline needs a depth test of its own. So the green is exactly what `CullInstances.glsl` keeps, not a test written again on the CPU or in another
shader, which could disagree with it at the borders. The previous version drew the `BoundingBox` components on the CPU, which are
not the bounds that the GPU culls with.

The same shader and the same inputs giving the same depth is what depth prepasses rely on in practice; GLSL guarantees it only with
`invariant gl_Position`. If red specks ever show on green meshes, that is the first thing to add, to `PickingVertex.glsl`.

The mask uses `PickingVertex.glsl` and discards the transparent texels as `SceneFragment.glsl` does, so the leaves keep their shape.

## What is left uncolored

Both passes cull for the layer `DebugFrustumIntersections`, so a mesh whose node has `HiddenInLayers` with it is drawn by the
scene and not colored. The ground of a forest needs it: one large mesh is in every frustum, and in green it covered the image.
The culling compute shader tests a bit of the instance against the layer of the view, so the same component also takes a mesh out
of the shadows (`ShadowCasters`). A model file says it with the `extras` of a glTF node, read by `ModelLoader`:
`{"HiddenInLayers": "DebugFrustumIntersections"}`, layer names separated by commas.

## The counts

`DebugFramebufferPanel` lists, as the demo did, how many meshes and triangles were asked for and how many the culling discarded.
They are the instance counts that the culling compute shader wrote in the draw commands of the kept view, read back by
`GpuScene::ReadCullingCounts()`; the totals come from the CPU copy of the instances, counting only the ones that the layer draws. A mesh here is an instance: an entity
with `Mesh`, `Material` and `WorldTransform`, one draw of one mesh.

Reading a buffer back makes the CPU wait for the GPU to finish everything before it, once per frame while the panel is open.
The usual way out is to copy the counts to a buffer of their own and read it a frame or two later, after a fence says it is ready:
worth it only if the wait shows up in the profiler.

## The halo

The halo is the mask blurred with a separable Gaussian: one pass along x, one along y, 9 taps each, with the weights of
LearnOpenGL's Bloom (https://learnopengl.com/Advanced-Lighting/Bloom, read on 2026-12-15). Separable means 18 reads for each
pixel instead of the 81 of the same kernel in 2D. The taps are 2 pixels apart (`HaloSpreadPixels`) instead of 1, so the halo
reaches about 8 pixels with a single pass in each direction; LearnOpenGL widens its blur by repeating the passes instead.

The mask is transparent black where it is empty, so blurring it averages the colors weighted by their coverage. The overlay
divides the color by the alpha to get the color back, and uses the alpha as the strength of the halo.

Wider outlines are a different problem: a brute force kernel grows with the square of the width, and the jump flooding algorithm
is the usual answer (Ben Golus, "The Quest for Very Wide Outlines"; cited from memory, the page could not be read). A halo of
a few pixels does not need it.

## With Vulkan

The three images (the mask, the mask blurred along x, the halo) are `Framebuffer`s, and the three pipelines are in
`RenderShaders`: `CullingMask`, `GaussianBlur`, `CullingOverlay`. Only the last one mixes what it draws with what is there
(`GpuGraphicsState::IsBlended`). An image cannot be read and drawn on in the same draw, so the overlay leaves nothing bound to its
two numbers when it ends: the next mask is drawn on the image that they had.

## The full-screen triangle

The blur and the overlay draw one triangle with corners (-1, -1), (3, -1), (-1, 3), made from `gl_VertexIndex` with no vertex buffer
(`FullScreenVertex.glsl`): it covers the view, and unlike two triangles it has no diagonal where the GPU shades some pixels twice
(common practice, from memory).

## Where the shown camera is said

The target culls with its own viewpoint, so the culled meshes are still there to be drawn in red, and the debug layer reads the
other camera from the `DebugView` of the target. A `CullingViewpoint` of `RenderTarget`, which made a target draw only what another
camera kept, was removed when the debug code was split from the game: see Docs/Debug.md.
