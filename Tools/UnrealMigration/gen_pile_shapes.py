"""The real shape of every model that can lie in a furniture pile: RuntimeData/furniture-pile-shapes.bin, read by FrontRoomsFurniturePileRuntime.
Points about two centimetres apart on the surface of the nearest level, and the way the surface faces there. Run it again when one of these models
was made anew:   blender -b --factory-startup --python gen_pile_shapes.py"""
import json
import math
import os
import struct
from pathlib import Path

import bpy
import numpy as np

CELL = .024
ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT / "Migration/Unreal/Content/FrontRooms/RuntimeData"
OURS = ROOT / "Migration/Unreal/SourceArt/Assets/Resources/Props/Models"


def points(file):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(file))
    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    at, out = [], []
    for o in [o for o in meshes if o.name.split(".")[0].endswith("_LOD0")] or meshes:
        mesh, world = o.data, np.array(o.matrix_world)
        mesh.calc_loop_triangles()
        corners = np.empty(len(mesh.vertices) * 3)
        mesh.vertices.foreach_get("co", corners)
        corners = corners.reshape(-1, 3) @ world[:3, :3].T + world[:3, 3]
        corners = np.stack((-corners[:, 0], corners[:, 2], -corners[:, 1]), 1)      # Unity's axes
        index = np.empty(len(mesh.loop_triangles) * 3, np.int32)
        mesh.loop_triangles.foreach_get("vertices", index)
        faces = corners[index.reshape(-1, 3)]
        normal = np.cross(faces[:, 1] - faces[:, 0], faces[:, 2] - faces[:, 0])
        length = np.linalg.norm(normal, axis=1)
        faces, normal = faces[length > 1e-12], -normal[length > 1e-12] / length[length > 1e-12, None]
        edge = np.max([np.linalg.norm(faces[:, i] - faces[:, (i + 1) % 3], axis=1) for i in range(3)], 0)
        steps = np.clip(np.ceil(edge / (CELL * .6)).astype(int), 1, 300)
        for k in np.unique(steps):
            some, way = faces[steps == k], normal[steps == k]
            i, j = np.meshgrid(np.arange(k + 1), np.arange(k + 1), indexing="ij")
            inside = i + j <= k
            u, v = i[inside] / k, j[inside] / k
            weight, turn = np.stack((1 - u - v, u, v), 1), max(1, 400000 // len(u))
            for c in range(0, len(some), turn):
                at.append(np.einsum("pb,tbc->tpc", weight, some[c:c + turn]).reshape(-1, 3))
                out.append(np.repeat(way[c:c + turn], len(weight), 0))
    at, out = np.concatenate(at), np.concatenate(out)
    cell, face = np.floor(at / CELL).astype(np.int64), np.abs(out).argmax(1)
    face = face * 2 + (out[np.arange(len(out)), face] > 0)
    _, first = np.unique((cell[:, 0] * 1000003 + cell[:, 1] * 1009 + cell[:, 2]) * 8 + face, return_index=True)
    return at[first], out[first]


rows = json.loads((DATA / "furniture-pile-catalog.json").read_text(encoding="utf-8"))["pieces"]
fresh = DATA / "furniture-pile-shapes.tmp"      # takes its place in one go: a game that starts meanwhile would otherwise read half a file and have no piles
with open(fresh, "wb") as file:
    file.write(struct.pack("<4sII", b"FRPS", 2, len(rows)))
    for row in rows:
        own = OURS / (row["kit"] + ".fbx")
        at, out = points(own if own.exists() else ROOT / row["modelSource"])
        name, packed = row["kit"].encode(), np.zeros(len(at), np.dtype([("at", "<i2", 3), ("out", "i1", 4)]))
        packed["at"], packed["out"][:, :3] = np.round(at * 1000), np.round(out * 100)
        file.write(struct.pack("<I", len(name)) + name + struct.pack("<I", len(at)) + packed.tobytes())
        print(f"[shape] {row['kit']}: {len(at)} points")
os.replace(fresh, DATA / "furniture-pile-shapes.bin")
