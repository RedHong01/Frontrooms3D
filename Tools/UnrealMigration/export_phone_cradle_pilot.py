#!/usr/bin/env python3
"""Build the PhoneCradle Unreal pilot input from a single Unity Git commit."""

from __future__ import annotations

import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import re
import subprocess


MODEL = "Kit_PhoneCradle"
MODEL_ROOT = "Assets/Resources/Props/Models"
FILES = tuple(f"{MODEL_ROOT}/{MODEL}{suffix}" for suffix in (".fbx", ".fbx.meta", ".json", ".json.meta"))
MANIFEST_NAME = "phone_cradle_manifest.json"
REQUIRED_ANCHORS = frozenset(("seat", "seat_up", "seat_front", "cord_in", "led_red", "led_green", "base"))
GUID_PATTERN = re.compile(rb"^guid: ([0-9a-fA-F]{32})\r?$", re.MULTILINE)
VERSION_PATTERN = re.compile(rb"^m_EditorVersion: (\S+)\s*$", re.MULTILINE)


def git(repo: Path, *args: str) -> bytes:
    env = dict(os.environ, GIT_NO_LAZY_FETCH="1", GIT_NO_REPLACE_OBJECTS="1", GIT_OPTIONAL_LOCKS="0")
    process = subprocess.run(["git", "-C", str(repo), *args], env=env, capture_output=True, check=False)
    if process.returncode:
        error = process.stderr.decode("utf-8", errors="replace").strip()
        raise ValueError(error or f"git {args[0]} failed")
    return process.stdout


def read_blob(repo: Path, commit: str, path: str) -> bytes:
    return git(repo, "cat-file", "blob", f"{commit}:{path}")


def number(value: object, label: str) -> float:
    if type(value) not in (float, int):
        raise ValueError(f"{label} must be a finite number")
    try:
        numeric = float(value)
    except OverflowError as error:
        raise ValueError(f"{label} must be a finite number") from error
    if not math.isfinite(numeric):
        raise ValueError(f"{label} must be a finite number")
    return numeric


def vector(value: object, size: int, label: str) -> list[float]:
    if not isinstance(value, list) or len(value) != size:
        raise ValueError(f"{label} must contain {size} coordinates")
    return [number(component, label) for component in value]


def read_anchors(value: object) -> dict[str, list[float]]:
    if not isinstance(value, list):
        raise ValueError("anchors must be an array")
    anchors = {}
    seen = set()
    for entry in value:
        name = entry.get("name") if isinstance(entry, dict) else None
        if not isinstance(name, str) or not name or name != name.strip() or name.casefold() in seen:
            raise ValueError("anchor names must be nonempty and unique, ignoring case")
        seen.add(name.casefold())
        anchors[name] = vector(entry.get("pos"), 3, f"anchor {name}")
    missing = REQUIRED_ANCHORS - anchors.keys()
    if missing:
        raise ValueError(f"missing phone cradle anchors: {', '.join(sorted(missing))}")
    seat = anchors["seat"]
    up = [a - b for a, b in zip(anchors["seat_up"], seat)]
    front = [a - b for a, b in zip(anchors["seat_front"], seat)]
    up_length, front_length = math.hypot(*up), math.hypot(*front)
    if not all(math.isfinite(length) and length > 1e-6 for length in (up_length, front_length)):
        raise ValueError("seat_up and seat_front must differ from seat")
    dot = sum((a / up_length) * (b / front_length) for a, b in zip(up, front))
    if abs(dot) >= 1.0 - 1e-6:
        raise ValueError("seat_up and seat_front must define a nondegenerate orientation")
    return anchors


def read_lod(sidecar: dict) -> dict:
    raw_distances = sidecar.get("lodDistances")
    if not isinstance(raw_distances, list) or not raw_distances:
        raise ValueError("lodDistances must be a nonempty array")
    distances = vector(raw_distances, len(raw_distances), "lodDistances")
    finite_distances = distances[:-1] if distances[-1] == -1 else distances
    if not finite_distances or any(distance <= 0 for distance in finite_distances) or any(
        low >= high for low, high in zip(finite_distances, finite_distances[1:])
    ):
        raise ValueError("LOD distances must increase, with an optional final -1 for no cull")
    lod = {"lodDistances": distances}
    if "lodRatios" in sidecar:
        raw_ratios = sidecar["lodRatios"]
        if not isinstance(raw_ratios, list) or not 0 < len(raw_ratios) <= len(distances):
            raise ValueError("lodRatios must contain up to one ratio per LOD distance")
        ratios = [None if value is None else number(value, "lodRatios") for value in raw_ratios]
        if any(ratio is not None and ratio != -1 and not 0 < ratio <= 1 for ratio in ratios):
            raise ValueError("LOD ratios must be in (0, 1], null or -1")
        lod["lodRatios"] = ratios
    return lod


def contract(sidecar: object) -> dict:
    if not isinstance(sidecar, dict) or sidecar.get("name") != MODEL:
        raise ValueError(f"sidecar must describe {MODEL}")
    if sidecar.get("noCollider") is not True or sidecar.get("colliders") != []:
        raise ValueError("phone cradle must explicitly declare noCollider and zero collider boxes")
    if sidecar.get("frontAxis") != "+Z":
        raise ValueError("phone cradle must use Unity's +Z front axis")
    lower = vector(sidecar.get("boundsMin"), 3, "boundsMin")
    upper = vector(sidecar.get("boundsMax"), 3, "boundsMax")
    footprint = vector(sidecar.get("footprintSize"), 2, "footprintSize")
    extent = [high - low for low, high in zip(lower, upper)]
    if any(not math.isfinite(size) or size <= 0 for size in extent) or any(size <= 0 for size in footprint):
        raise ValueError("bounds and footprint dimensions must be positive and finite")
    if not all(math.isclose(size, extent[axis], rel_tol=0, abs_tol=0.001) for size, axis in zip(footprint, (0, 2))):
        raise ValueError("footprint dimensions must match sidecar X/Z bounds within 1 mm")
    return {
        "name": MODEL,
        "units": "metres",
        "frontAxis": "+Z",
        "boundsMin": lower,
        "boundsMax": upper,
        "footprintSize": footprint,
        "noCollider": True,
        "anchors": read_anchors(sidecar.get("anchors")),
        **read_lod(sidecar),
    }


def read_pilot(repo: Path, revision: str) -> tuple[dict, dict[str, bytes]]:
    commit = git(repo, "rev-parse", "--verify", "--end-of-options", f"{revision}^{{commit}}").decode().strip()
    blobs = {path: read_blob(repo, commit, path) for path in FILES}
    mesh = blobs[FILES[0]]
    if not mesh.startswith((b"Kaydara FBX Binary  \x00\x1a\x00", b"; FBX")):
        raise ValueError("phone cradle mesh is not an FBX blob")
    guids = []
    for path in (FILES[1], FILES[3]):
        matches = GUID_PATTERN.findall(blobs[path])
        if len(matches) != 1:
            raise ValueError(f"{path} must contain one Unity GUID")
        guids.append(matches[0].lower())
    if guids[0] == guids[1]:
        raise ValueError("the FBX and sidecar Unity GUIDs must be different")
    version = VERSION_PATTERN.search(read_blob(repo, commit, "ProjectSettings/ProjectVersion.txt"))
    if version is None:
        raise ValueError("the Unity Editor version is missing from the source commit")
    return {
        "schema": "frontrooms.unreal.phone-cradle-pilot",
        "schemaVersion": 1,
        "sourceCommit": commit,
        "unityVersion": version.group(1).decode("ascii"),
        "files": {path: {"bytes": len(data), "sha256": hashlib.sha256(data).hexdigest()} for path, data in blobs.items()},
        "contract": contract(json.loads(blobs[FILES[2]])),
    }, blobs


def write_pilot(output: Path, manifest: dict, blobs: dict[str, bytes]) -> None:
    output.mkdir()
    written = []
    try:
        for name, data in blobs.items():
            path = output / name
            path.parent.mkdir(parents=True, exist_ok=True)
            with path.open("xb") as asset:
                written.append(path)
                asset.write(data)
        marker = output / MANIFEST_NAME
        temporary_marker = marker.with_suffix(".tmp")
        with temporary_marker.open("xb") as document:
            written.append(temporary_marker)
            text = json.dumps(manifest, allow_nan=False, sort_keys=True, indent=2) + "\n"
            document.write(text.encode("utf-8"))
        temporary_marker.rename(marker)
    except (OSError, ValueError):
        for path in reversed(written):
            path.unlink(missing_ok=True)
        folder = (output / MODEL_ROOT)
        while folder != output:
            if folder.is_dir():
                folder.rmdir()
            folder = folder.parent
        output.rmdir()
        raise


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[2], help="Unity source Git checkout")
    parser.add_argument("--revision", required=True, help="Unity source commit or ref to resolve once")
    parser.add_argument("--output", type=Path, required=True, help="new directory outside the Unity source checkout")
    args = parser.parse_args()
    try:
        repo = Path(os.fsdecode(git(args.root, "rev-parse", "--show-toplevel").rstrip(b"\n"))).resolve()
        output = args.output.resolve()
        if output.is_relative_to(repo):
            raise ValueError("output must be outside the Unity source checkout")
        manifest, blobs = read_pilot(repo, args.revision)
        write_pilot(output, manifest, blobs)
    except (OSError, ValueError) as error:
        parser.exit(1, f"phone cradle export: {error}\n")
    print(f"{manifest['sourceCommit']} -> {output / MANIFEST_NAME}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
