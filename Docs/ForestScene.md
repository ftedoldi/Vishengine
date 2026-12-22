# Forest scene

A forest of about a thousand trees around a path, to show the frustum culling (see FrustumCullingView.md) on a scene where it
matters, as in the demo the user wanted to show in a video. It is made by two scripts in `Tools/Forest/`:

```
python Tools/Forest/fetch_assets.py <sources>
blender -b --factory-startup --python Tools/Forest/make_forest.py -- <sources> Assets/Forest/Forest.glb [tree count]
Vishengine.exe Assets/Forest/Forest.glb
```

## Sources

Three trees of Poly Haven, CC0: Island Tree 01, 02 and 03 (https://polyhaven.com/models), with 1k textures, and the ground
texture Forest Leaves 02. `fetch_assets.py` reads their files from the public API (https://api.polyhaven.com/files/<name>).

## From a scanned tree to one for real time

A Poly Haven tree has from 1 to 5 million triangles: Island Tree 02 has 27 thousand in the trunk, 330 thousand in the
twigs and 715 thousand in the leaves, which are 29,781 small curved surfaces of 24 triangles each, with the picture of a leaf on a
rectangle of the texture. A thousand of them could not be drawn, and the engine draws the scene twice when the culling view is
open, and more for the shadows and the overlay. `make_forest.py` keeps about 25 thousand triangles of each:

- each leaf becomes one quad, with its corners where the corners of its rectangle in the texture are (the points of the leaf with
  the smallest and largest u + v and u - v); 7000 leaves are kept, chosen at random, and each is made larger by
  (all / kept)^0.35, up to 2.5 times, so that the crown keeps about its volume. The exponent is mine, chosen by eye: the full
  compensation of the area, the square root, makes the leaves into blobs. Removing leaves and enlarging the others is what
  foliage level of detail usually does (from memory, no source read);
- the twigs and the trunk go down to 8000 and 3000 triangles with the Decimate modifier of Blender (collapse);
- the glTF of Poly Haven uses the color of the leaves without their mask, which comes apart (`leaves_alpha`): the script
  puts the mask in the alpha of the color, which `SceneFragment.glsl` reads to cut the leaves out;
- the materials keep only the color texture, the only one the engine reads.

The trees are linked copies in Blender, and the exporter writes their mesh once: the glTF has 1001 nodes and 4 meshes, and
`ModelLoader` makes one asset for each mesh of the file, so `GpuScene` draws each part of a tree kind (trunk, twigs, leaves) with one command for all its instances.

The ground has `HiddenInLayers` = `DebugFrustumIntersections` in its glTF extras (exported with `export_extras`), so the
culling view does not color it: see Docs/FrustumCullingView.md.

## What the scene shows of the engine

Read in the code, not yet seen on screen: the shadow pass draws with `EmptyFragment.glsl`, which does not read the textures, so
the leaves cast the shadow of their whole quads. And alpha cut out from mipmapped textures loses leaves in the distance, as the
average of the alpha falls below the threshold (a known effect, from memory).
