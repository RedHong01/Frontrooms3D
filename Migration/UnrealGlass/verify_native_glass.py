"""Verify the native ABI against the authored Blender/Unity fracture fixtures."""

import argparse
from collections import Counter
import ctypes
import hashlib
import json
import math
from pathlib import Path


PROFILES = {
    "Annealed6": 0,
    "Annealed6_WebGL": 1,
    "Annealed6_Cinematic": 2,
    "Tempered6": 3,
}


class Vertex(ctypes.Structure):
    _fields_ = [
        ("position", ctypes.c_float * 3),
        ("normal", ctypes.c_float * 3),
        ("color", ctypes.c_uint8 * 4),
        ("uv0", ctypes.c_float * 2),
        ("uv1", ctypes.c_float * 4),
    ]


def bind(library, name, return_type, *arguments):
    function = getattr(library, "FrontRoomsGlass" + name)
    function.restype = return_type
    function.argtypes = arguments
    return function


def compare(expected, actual, path="$"):
    if type(actual) is not type(expected):
        if isinstance(actual, (int, float)) and isinstance(expected, (int, float)):
            if abs(actual - expected) < 1e-10:
                return
        raise AssertionError(f"{path}: expected {type(expected).__name__}, got {type(actual).__name__}")
    if isinstance(expected, dict):
        assert actual.keys() == expected.keys(), f"{path}: object fields differ"
        for key in expected:
            compare(expected[key], actual[key], f"{path}.{key}")
    elif isinstance(expected, list):
        assert len(actual) == len(expected), f"{path}: expected {len(expected)} entries, got {len(actual)}"
        for index, pair in enumerate(zip(expected, actual)):
            compare(*pair, f"{path}[{index}]")
    elif isinstance(expected, float):
        assert abs(actual - expected) < 1e-10, f"{path}: expected {expected}, got {actual}"
    else:
        assert actual == expected, f"{path}: expected {expected}, got {actual}"


def read_mesh(handle, stage, size, read):
    vertex_count = ctypes.c_int32()
    index_count = ctypes.c_int32()
    assert size(handle, stage, ctypes.byref(vertex_count), ctypes.byref(index_count)) == 1
    vertices = (Vertex * vertex_count.value)()
    indices = (ctypes.c_uint16 * index_count.value)()
    assert read(handle, stage, vertices, len(vertices), indices, len(indices)) == 1
    assert len(indices) % 3 == 0
    assert all(index < len(vertices) for index in indices)
    assert all(math.isfinite(axis) for vertex in vertices for axis in vertex.position)
    assert all(math.isfinite(axis) for vertex in vertices for axis in vertex.normal)
    return vertices, list(zip(indices[0::3], indices[1::3], indices[2::3]))


class Shard(ctypes.Structure):
    _fields_ = [(name, ctypes.c_int32) for name in (
        "id", "sideStart", "sideCount", "faceStart", "faceCount", "hullStart", "hullCount", "wave")
    ] + [(name, ctypes.c_float) for name in (
        "centerX", "centerY", "centerZ", "centroidX", "centroidY", "area", "milliseconds", "speed")
    ]


def verify_debris(handle, pane, pattern, size, read):
    count = ctypes.c_int32()
    point_count = ctypes.c_int32()
    assert size(handle, ctypes.byref(count), ctypes.byref(point_count)) == 1
    shards = (Shard * count.value)()
    point_type = ctypes.c_float * 3
    points = (point_type * point_count.value)()
    assert read(handle, shards, len(shards), points, len(points)) == 1
    expected = {part["id"]: part for part in pattern["pieces"] if part["kind"] == "shard"}
    assert len(shards) == len(expected)
    triangles = []
    for shard in shards:
        part = expected.pop(shard.id)
        release = part["release"]
        assert shard.wave == release["wave"]
        assert shard.milliseconds == ctypes.c_float(release["ms"]).value
        assert shard.speed == ctypes.c_float(release["speed"]).value
        assert shard.area == ctypes.c_float(part["area"]).value
        assert (shard.centroidX, shard.centroidY) == tuple(ctypes.c_float(c).value for c in part["centroid"])
        assert shard.hullCount == 2 * len(part["poly"])
        assert shard.hullStart >= 0 and shard.hullStart + shard.hullCount <= len(points)
        caps = points[shard.hullStart:shard.hullStart + shard.hullCount]
        for high, low in zip(caps[:len(caps) // 2], caps[len(caps) // 2:]):
            assert math.isclose(math.dist(high, low), .006, abs_tol=2e-7)
        for start, length in ((shard.sideStart, shard.sideCount), (shard.faceStart, shard.faceCount)):
            assert start >= 0 and length > 0 and start % 3 == 0 and length % 3 == 0
            assert start + length <= len(pane) * 3
            triangles.extend(range(start // 3, (start + length) // 3))
    assert len(triangles) == len(set(triangles))
    return len(shards), len(points), len(triangles)


def main():
    root = Path(__file__).resolve().parents[2]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    references = root / "Tools" / "Blender" / "glass" / "golden"
    index = json.loads((references / "index.json").read_text(encoding="utf-8"))["cases"]

    library = ctypes.CDLL(str(args.library.resolve()))
    int32 = ctypes.c_int32
    raw = ctypes.c_void_p
    version = bind(library, "AbiVersion", int32)
    create = bind(library, "Create", raw, ctypes.c_uint32, ctypes.c_double, ctypes.c_double,
                  ctypes.c_double, int32, int32, int32, ctypes.c_float, ctypes.c_float)
    destroy = bind(library, "Destroy", None, raw)
    pattern_json = bind(library, "ReadPatternJson", int32, raw, raw, int32)
    size = bind(library, "MeshSize", int32, raw, int32, ctypes.POINTER(int32), ctypes.POINTER(int32))
    read = bind(library, "ReadMesh", int32, raw, int32, ctypes.POINTER(Vertex), int32,
                ctypes.POINTER(ctypes.c_uint16), int32)

    debris_size = bind(library, "DebrisSize", int32, raw, ctypes.POINTER(int32), ctypes.POINTER(int32))
    read_debris = bind(library, "ReadDebris", int32, raw, ctypes.POINTER(Shard), int32,
                       ctypes.POINTER(ctypes.c_float * 3), int32)
    assert ctypes.sizeof(Shard) == 64
    assert version() == 1
    assert ctypes.sizeof(Vertex) == 52
    results = []
    for number, expected in enumerate(index):
        filename = expected["file"]
        golden = (references / filename).read_bytes()
        assert hashlib.sha256(golden).hexdigest() == expected["sha256"], filename
        rotation = math.nan if number < 9 else expected["rotation_deg"]
        handle = create(expected["seed"], *expected["impact_root"], rotation, expected["side"],
                        PROFILES[expected["profile"]], int(expected["band_mode"] == "stop"), 8.0, 2.0)
        assert handle, f"Unity fracture failed for {filename}"
        try:
            length = pattern_json(handle, None, 0)
            assert length > 0
            output = ctypes.create_string_buffer(length)
            assert pattern_json(handle, output, len(output)) == length
            actual = json.loads(output.raw)
            expected_pattern = json.loads(golden)
            compare(expected_pattern, actual, filename)
            fins, stage1 = read_mesh(handle, 1, size, read)
            pane, stage2 = read_mesh(handle, 2, size, read)
            teeth, stage3 = read_mesh(handle, 3, size, read)
            assert (len(stage1) > 0) == bool(actual.get("stage1", {}).get("cracks")), filename
            assert (len(stage2) > 0) == (expected["profile"] != "Tempered6"), filename
            assert not (Counter(stage3) - Counter(stage2)), f"{filename}: unmatched tooth triangle"
            assert len(pane) == len(teeth), "teeth must share the stage 2 vertex coordinates"
            if stage3:
                assert all(bytes(a) == bytes(b) for a, b in zip(pane, teeth)), filename
            for vertex in list(fins) + list(pane):
                assert tuple(vertex.uv1[:2]) == (8.0, 2.0), filename

            shard_count, hull_points, shard_triangles = verify_debris(handle, stage2, actual, debris_size, read_debris)
            assert shard_triangles + len(stage3) == len(stage2), filename

            results.append({
                "file": filename,
                "pattern": "matched",
                "byteIdentical": output.raw.rstrip() == golden.rstrip(),
                "stageTriangles": [len(stage1), len(stage2), len(stage3)],
                "shards": shard_count,
                "hullPoints": hull_points
            })
        finally:
            destroy(handle)

    report = {
        "schema": "frontrooms.unreal.glass-native-parity",
        "status": "passed",
        "abi": version(),
        "cases": results,
    }
    if args.report:
        args.report.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    exact = sum(result["byteIdentical"] for result in results)
    print(f"Native fracture patterns matched {len(results)} authored fixtures ({exact} byte-identical).")


if __name__ == "__main__":
    main()
