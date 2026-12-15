"""Downloads the CC0 sources of the forest scene from Poly Haven: the trees in glTF with 1k textures, the masks of their leaves,
and a texture for the ground. See Docs/ForestScene.md.

Usage: python fetch_assets.py <folder>
"""
import json
import os
import sys
import urllib.request

TREES = ["island_tree_01", "island_tree_02", "island_tree_03"]
GROUND = "forest_leaves_02"
RESOLUTION = "1k"


def read(url):
    request = urllib.request.Request(url, headers={"User-Agent": "asset-fetch"})
    with urllib.request.urlopen(request) as response:
        return response.read()


def save(url, path):
    if os.path.exists(path):
        return
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as file:
        file.write(read(url))
    print(path)


def fetch_tree(name, folder):
    files = json.loads(read(f"https://api.polyhaven.com/files/{name}"))
    gltf = files["gltf"][RESOLUTION]["gltf"]
    save(gltf["url"], os.path.join(folder, name, os.path.basename(gltf["url"])))
    for path, include in gltf["include"].items():
        save(include["url"], os.path.join(folder, name, path))
    # The glTF does not use it: its leaves are drawn whole.
    save(files["leaves_alpha"][RESOLUTION]["png"]["url"], os.path.join(folder, name, f"{name}_leaves_alpha.png"))


def fetch_ground(folder):
    files = json.loads(read(f"https://api.polyhaven.com/files/{GROUND}"))
    save(files["Diffuse"][RESOLUTION]["jpg"]["url"], os.path.join(folder, "ground", f"{GROUND}_diffuse.jpg"))


if __name__ == "__main__":
    target = sys.argv[1]
    for tree in TREES:
        fetch_tree(tree, target)
    fetch_ground(target)
