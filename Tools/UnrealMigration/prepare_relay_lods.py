"""Split the original Relay FBX into Unreal's three skeletal LOD inputs.

Run with Blender's background Python. Keep the FBX geometry, weights, bind
matrices and axis metadata verbatim. Only mesh/skin connections are culled.
"""
from collections import Counter
from pathlib import Path
import sys

from io_scene_fbx import encode_bin, parse_fbx


WRITERS = dict(zip("BCZYIFDLRSilfdbc", (
    "add_bool", "add_char", "add_int8", "add_int16", "add_int32",
    "add_float32", "add_float64", "add_int64", "add_bytes", "add_string",
    "add_int32_array", "add_int64_array", "add_float32_array", "add_float64_array",
    "add_bool_array", "add_byte_array",
), strict=True))


def clone_element(node):
    output = encode_bin.FBXElem(node.id)
    for kind, value in zip(node.props_type, node.props, strict=True):
        getattr(output, WRITERS[chr(kind)])(value)
    output.elems.extend(clone_element(child) for child in node.elems)
    return output


def part(node, tag):
    return next(child for child in node.elems if child.id == tag)


def model_name(node):
    return node.props[1].partition(b"\0\1")[0].decode("utf-8")


def prune(scene, mesh_name):
    objects = part(scene, b"Objects")
    connections = part(scene, b"Connections")
    by_id = {node.props[0]: node for node in objects.elems}
    mesh_nodes = [node for node in objects.elems if node.id == b"Model" and node.props[2] == b"Mesh"]
    selected = [node for node in mesh_nodes if model_name(node) == mesh_name]
    if len(selected) != 1 or len(mesh_nodes) != 3:
        raise ValueError(f"Expected exactly three Relay LOD mesh nodes including {mesh_name}")
    removed = {node.props[0] for node in mesh_nodes if node is not selected[0]}
    while True:
        unused = {
            source
            for link in connections.elems
            for relation, source, destination in (link.props[:3],)
            if relation == b"OO" and destination in removed and source in by_id
            and by_id[source].id in (b"Geometry", b"Deformer")
        }
        if unused <= removed:
            break
        removed.update(unused)
    objects.elems[:] = [node for node in objects.elems if node.props[0] not in removed]
    connections.elems[:] = [
        link for link in connections.elems if not removed.intersection(link.props[1:3])
    ]
    for pose in (node for node in objects.elems if node.id == b"Pose"):
        pose.elems[:] = [
            child for child in pose.elems
            if child.id != b"PoseNode" or part(child, b"Node").props[0] not in removed
        ]
        part(pose, b"NbPoseNodes").props[0] = sum(child.id == b"PoseNode" for child in pose.elems)
    counts = Counter(node.id for node in objects.elems)
    definitions = part(scene, b"Definitions")
    part(definitions, b"Count").props[0] = len(objects.elems) + counts.get(b"GlobalSettings", 0) + 1
    for definition in (node for node in definitions.elems if node.id == b"ObjectType"):
        kind = definition.props[0]
        if kind != b"GlobalSettings":
            part(definition, b"Count").props[0] = counts[kind]
    return scene


def main():
    source, output = map(Path, sys.argv[sys.argv.index("--") + 1:])
    output.mkdir(parents=True, exist_ok=True)
    for lod in range(3):
        scene, version = parse_fbx.parse(str(source))
        name = f"Relay_NightShift_LOD{lod}"
        with encode_bin.FBXElem.enable_multithreading_cm():
            root = clone_element(prune(scene, name))
        encode_bin.write(str(output / f"{name}.fbx"), root, version)


if __name__ == "__main__":
    main()
