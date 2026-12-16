"""Makes the forest scene: the Poly Haven trees reduced for real time, scattered on a ground around a path. See Docs/ForestScene.md.

Run it with Blender, on the folder written by fetch_assets.py:
    blender -b --factory-startup --python make_forest.py -- <sources folder> <output .glb> [tree count]
"""
import math
import os
import random
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

TREES = ["island_tree_01", "island_tree_02", "island_tree_03"]
GROUND_TEXTURE = os.path.join("ground", "forest_leaves_02_diffuse.jpg")

# What is kept of each tree.
LEAF_COUNT = 7000
BRANCH_TRIANGLES = 8000
TRUNK_TRIANGLES = 3000

# Blender is Z up, and the camera of the editor looks along +Y here (-Z in glTF), from the origin.
FOREST_SIDE = 160.0
GROUND_MARGIN = 20.0
GROUND_TILE = 4.0
EYE_HEIGHT = 1.7
TREE_COUNT = 1000
MIN_SPACING = 3.5
TREE_SCALES = (1.8, 2.6)
PATH_HALF_WIDTH = 3.0
PATH_SWAY = 6.0
PATH_WAVELENGTH = 25.0
SEED = 7


def triangle_count(obj):
    return sum(len(polygon.vertices) - 2 for polygon in obj.data.polygons)


def select_only(objects):
    bpy.ops.object.select_all(action="DESELECT")
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]


def import_tree(sources, name):
    folder = os.path.join(sources, name)
    gltf = next(f for f in os.listdir(folder) if f.endswith(".gltf"))
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.join(folder, gltf))
    meshes = [obj for obj in set(bpy.data.objects) - before if obj.type == "MESH"]
    select_only(meshes)
    if len(meshes) > 1:
        bpy.ops.object.join()
    tree = bpy.context.view_layer.objects.active
    tree.parent = None
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    for obj in set(bpy.data.objects) - before - {tree}:
        bpy.data.objects.remove(obj)
    return tree


def split_by_material(tree):
    """The parts of a tree by the suffix of their material: trunk, branches, leaves."""
    select_only([tree])
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.separate(type="MATERIAL")
    bpy.ops.object.mode_set(mode="OBJECT")
    parts = {}
    for obj in bpy.context.selected_objects:
        material = obj.data.materials[obj.data.polygons[0].material_index]
        kind = "leaves" if material.name.endswith("_leaves") else "branches" if material.name.endswith("_branches") else "trunk"
        obj.data.materials.clear()
        obj.data.materials.append(material)
        for polygon in obj.data.polygons:
            polygon.material_index = 0
        parts[kind] = obj
    return parts


def find_leaves(obj):
    """Each leaf (a connected piece) as the four points at the corners of its rectangle in the texture, and its normal."""
    mesh = bmesh.new()
    mesh.from_mesh(obj.data)
    uv = mesh.loops.layers.uv.active
    mesh.faces.ensure_lookup_table()
    seen = set()
    leaves = []
    for face in mesh.faces:
        if face.index in seen:
            continue
        stack = [face]
        seen.add(face.index)
        loops = []
        normal = Vector()
        while stack:
            current = stack.pop()
            normal += current.normal * current.calc_area()
            loops.extend(current.loops)
            for edge in current.edges:
                for neighbour in edge.link_faces:
                    if neighbour.index not in seen:
                        seen.add(neighbour.index)
                        stack.append(neighbour)
        corners = []
        for key in (lambda l: -l[uv].uv.x - l[uv].uv.y, lambda l: l[uv].uv.x - l[uv].uv.y,
                    lambda l: l[uv].uv.x + l[uv].uv.y, lambda l: l[uv].uv.y - l[uv].uv.x):
            corner = max(loops, key=key)
            corners.append((corner.vert.co.copy(), corner[uv].uv.copy()))
        leaves.append((corners, normal))
    mesh.free()
    return leaves


def reduce_leaves(obj, count, rng):
    """Replaces the leaves with a quad each, keeps count of them, and makes them larger to cover about as much."""
    leaves = find_leaves(obj)
    kept = rng.sample(leaves, min(count, len(leaves)))
    scale = min(2.5, (len(leaves) / len(kept)) ** 0.35)
    points, faces, texcoords = [], [], []
    for corners, normal in kept:
        center = sum((point for point, _ in corners), Vector()) / 4
        quad = [(center + (point - center) * scale, texcoord) for point, texcoord in corners]
        if (quad[1][0] - quad[0][0]).cross(quad[3][0] - quad[0][0]).dot(normal) < 0:
            quad.reverse()
        first = len(points)
        points.extend(point for point, _ in quad)
        texcoords.extend(texcoord for _, texcoord in quad)
        faces.append((first, first + 1, first + 2, first + 3))
    mesh = bpy.data.meshes.new(obj.data.name)
    mesh.from_pydata(points, [], faces)
    mesh.uv_layers.new(name="UVMap").data.foreach_set("uv", [c for texcoord in texcoords for c in texcoord])
    mesh.materials.append(obj.data.materials[0])
    obj.data = mesh
    print(f"  leaves: {len(kept)} of {len(leaves)}, scaled by {scale:.2f}")


def decimate(obj, triangles):
    before = triangle_count(obj)
    if before <= triangles:
        return
    modifier = obj.modifiers.new("Decimate", "DECIMATE")
    modifier.ratio = triangles / before
    select_only([obj])
    bpy.ops.object.modifier_apply(modifier=modifier.name)
    print(f"  {obj.name}: {before} -> {triangle_count(obj)} triangles")


def base_color_image(material):
    principled = next(node for node in material.node_tree.nodes if node.type == "BSDF_PRINCIPLED")
    return principled.inputs["Base Color"].links[0].from_node.image


def with_alpha(image, alpha_path, folder):
    """The image with the alpha of another one of the same size, saved as a png."""
    alpha = bpy.data.images.load(alpha_path)
    width, height = image.size
    assert tuple(alpha.size) == (width, height), "the mask must have the size of the color"
    colors = np.empty(width * height * 4, dtype=np.float32)
    image.pixels.foreach_get(colors)
    mask = np.empty(width * height * 4, dtype=np.float32)
    alpha.pixels.foreach_get(mask)
    colors[3::4] = mask[0::4]
    merged = bpy.data.images.new(image.name + "_alpha", width, height, alpha=True)
    merged.pixels.foreach_set(colors)
    merged.filepath_raw = os.path.join(folder, merged.name + ".png")
    merged.file_format = "PNG"
    merged.save()
    return merged


def make_material(name, image, two_sided, with_transparency):
    """A material with only its color texture: the engine reads no other."""
    material = bpy.data.materials.new(name)
    if material.node_tree is None:
        material.use_nodes = True
    material.use_backface_culling = not two_sided
    nodes = material.node_tree.nodes
    principled = next(node for node in nodes if node.type == "BSDF_PRINCIPLED")
    texture = nodes.new("ShaderNodeTexImage")
    texture.image = image
    material.node_tree.links.new(texture.outputs["Color"], principled.inputs["Base Color"])
    if with_transparency:
        material.node_tree.links.new(texture.outputs["Alpha"], principled.inputs["Alpha"])
    return material


def make_tree(sources, name, rng):
    """One tree, ready for real time, with its base at the origin."""
    print(name)
    parts = split_by_material(import_tree(sources, name))
    leaves = parts["leaves"]
    reduce_leaves(leaves, LEAF_COUNT, rng)
    decimate(parts["branches"], BRANCH_TRIANGLES)
    decimate(parts["trunk"], TRUNK_TRIANGLES)
    alpha = os.path.join(sources, name, f"{name}_leaves_alpha.png")
    for kind, obj in parts.items():
        old = obj.data.materials[0]
        image = with_alpha(base_color_image(old), alpha, bpy.app.tempdir) if kind == "leaves" else base_color_image(old)
        obj.data.materials[0] = make_material(old.name, image, two_sided=kind != "trunk", with_transparency=kind == "leaves")
    select_only([parts["trunk"], parts["branches"], leaves])
    bpy.ops.object.join()
    tree = bpy.context.view_layer.objects.active
    tree.name = name
    lowest = min(vertex.co.z for vertex in tree.data.vertices)
    tree.data.transform(Matrix.Translation((0, 0, -lowest)))
    print(f"  {triangle_count(tree)} triangles")
    return tree


def is_on_path(x, y):
    return y > -PATH_HALF_WIDTH and abs(x - PATH_SWAY * math.sin(y / PATH_WAVELENGTH)) < PATH_HALF_WIDTH


def find_places(count, rng):
    """Random places on the ground, apart from each other and off the path (a grid of cells keeps the test local)."""
    half = FOREST_SIDE / 2
    cells = {}
    places = []
    for _ in range(count * 30):
        if len(places) == count:
            break
        x, y = rng.uniform(-half, half), rng.uniform(-half, half)
        if is_on_path(x, y):
            continue
        cell = (int(x // MIN_SPACING), int(y // MIN_SPACING))
        neighbours = (cells.get((cell[0] + i, cell[1] + j)) for i in (-1, 0, 1) for j in (-1, 0, 1))
        if any(other and math.dist(other, (x, y)) < MIN_SPACING for other in neighbours):
            continue
        cells[cell] = (x, y)
        places.append((x, y))
    return places


def plant(templates, places, rng):
    collection = bpy.context.scene.collection
    for index, (x, y) in enumerate(places):
        tree = rng.choice(templates).copy()
        tree.name = f"Tree.{index:04}"
        tree.location = (x, y, -EYE_HEIGHT)
        tree.rotation_euler = (0, 0, rng.uniform(0, 2 * math.pi))
        tree.scale = (rng.uniform(*TREE_SCALES),) * 3
        collection.objects.link(tree)
    for template in templates:
        bpy.data.objects.remove(template)


def make_ground(sources):
    side = FOREST_SIDE + 2 * GROUND_MARGIN
    bpy.ops.mesh.primitive_plane_add(size=side, location=(0, 0, -EYE_HEIGHT))
    ground = bpy.context.view_layer.objects.active
    ground.name = "Ground"
    repeats = side / GROUND_TILE
    texcoords = ground.data.uv_layers.active.data
    for texcoord in texcoords:
        texcoord.uv = texcoord.uv * repeats
    image = bpy.data.images.load(os.path.join(sources, GROUND_TEXTURE))
    ground.data.materials.append(make_material("ground", image, two_sided=False, with_transparency=False))
    # Read by ModelLoader: never culled, the ground would cover the culling debug view with its color.
    ground["HiddenInLayers"] = "DebugFrustumIntersections"


def main():
    arguments = sys.argv[sys.argv.index("--") + 1:]
    sources, output = arguments[0], arguments[1]
    count = int(arguments[2]) if len(arguments) > 2 else TREE_COUNT
    rng = random.Random(SEED)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    templates = [make_tree(sources, name, rng) for name in TREES]
    places = find_places(count, rng)
    plant(templates, places, rng)
    make_ground(sources)
    print(f"{len(places)} trees")
    bpy.ops.export_scene.gltf(filepath=output, export_format="GLB", export_image_format="AUTO", export_extras=True)


main()
