"""Finer copies of office props for the Unreal build only: Unity's own model scripts, run again with rounder rounds, a hair of a
round on every edge that was left sharp, and cords that bend instead of kinking.

Unity keeps its budgets. Size, origin, slots, sockets and collision come from the same scripts and do not change; what was the
nearest level there is about the second level here. The files land under Migration/Unreal/SourceArt with the path the Unity model
has under the repository root, and export_asset_bridge.mjs imports such a file instead of the Unity one.

Run (Blender 4.5, no downloads):
  blender -b --factory-startup --python Tools/UnrealMigration/gen_unreal_props.py -- \\
      [--kit Tools/Blender/frontrooms_kit] [--out Migration/Unreal/SourceArt] [--preview <folder>] water_cooler trash_bin ...
"""
import argparse
import importlib
import json
import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
MODELS = Path("Assets/Resources/Props/Models")
STEP = .0045        # metres along a round between two edges: under a pixel and a half from an arm's length
FINEST = 72
# Models that are built anew for this build, by the name of the Unity script whose place they take: model, module here, builder.
ANEW = {
    "station_counter": (("Kit_StationCounter_Run120", "unreal_station_counter", "build"),),
    "station_counter_075": (("Kit_StationCounter_Run075", "unreal_station_counter", "build_short"),),
    "station_counter_end": (("Kit_StationCounter_End", "unreal_station_counter", "build_end"),),
    "run_janitor_cart": (("Kit_JanitorCart", "unreal_janitor_cart", "build"),),
    "run_bumper_rail": (("Kit_BumperRail_1200", "unreal_bumper_rail", "build"), ("Kit_BumperRail_1200_A", "unreal_bumper_rail", "build_a"),
                        ("Kit_BumperRail_1200_B", "unreal_bumper_rail", "build_b"), ("Kit_BumperRail_1200_AB", "unreal_bumper_rail", "build_ab")),
}
# The records boxes come in several forms each, the first under Unity's name.
for _tail, _forms in (("", "ABCD"), ("_LidOff", "AB"), ("_Stack3", "ABC"), ("_Stack5", "ABC"), ("_Sagging", "ABC"), ("_Plain", "AB"), ("_FlatBundle", "A")):
    _names = ["Kit_RecordsCarton" + _tail + ("" if _form == "A" else "__" + _form) for _form in _forms]
    ANEW["structures_records_carton" + {"_LidOff": "_lid_off", "_FlatBundle": "_flat_bundle"}.get(_tail, _tail.lower())] = tuple((_name, "unreal_records_cartons", "build" + _name[3:]) for _name in _names)


def around(radius, asked):
    """How many sides a round of this radius needs, at least what the script asked for."""
    return max(asked, min(FINEST, 4 * math.ceil(2 * math.pi * abs(radius) / STEP / 4)))


def eased(points, vector):
    """A cord's corners as bends: every inner point gives way to three on a curve through its neighbourhood."""
    points = [vector(p) for p in points]
    out = [points[0]]
    for before, at, after in zip(points, points[1:], points[2:]):
        reach = .42 * min((at - before).length, (after - at).length)
        a, b = at + (before - at).normalized() * reach, at + (after - at).normalized() * reach
        for t in (0, .25, .5, .75, 1):
            out.append(a * (1 - t) ** 2 + at * 2 * t * (1 - t) + b * t * t)
    return out + [points[-1]]


def refine(kitlib):
    from mathutils import Vector
    Kit = kitlib.Kit
    box, cylinder, lathe, tube = Kit.box, Kit.cylinder, Kit.lathe, Kit.tube

    def fine_box(self, size, loc, slot, bevel=.004, segments=2, **more):
        thin = min(size)
        if bevel <= 0 and thin > .003:
            bevel, segments = min(.0009, thin * .2), 1
        elif bevel > .003:
            segments = max(segments, 4)
        return box(self, size, loc, slot, bevel=bevel, segments=segments, **more)

    def fine_cylinder(self, radius, depth, loc, slot, verts=24, bevel=.003, segments=2, radius_top=None, **more):
        if bevel <= 0 and radius > .006:
            bevel, segments = min(.0010, depth * .2), 2
        return cylinder(self, radius, depth, loc, slot, verts=around(max(radius, radius_top or 0), verts), bevel=bevel, segments=segments,
                        radius_top=radius_top, **more)

    def fine_lathe(self, profile, loc, slot, verts=32, **more):
        return lathe(self, profile, loc, slot, verts=around(max(r for r, _ in profile), verts), **more)

    def fine_tube(self, points, radius, slot, verts=12, **more):
        return tube(self, eased(points, Vector) if len(points) > 2 else points, radius, slot, verts=max(verts, 10), **more)

    Kit.box, Kit.cylinder, Kit.lathe, Kit.tube = fine_box, fine_cylinder, fine_lathe, fine_tube
    return lambda: (setattr(Kit, "box", box), setattr(Kit, "cylinder", cylinder), setattr(Kit, "lathe", lathe), setattr(Kit, "tube", tube))


def number(kit, orders):
    """The title's scenes give every level of a model its finishes by number, so those keep theirs and new ones follow."""
    import bmesh
    for order, model in zip(orders, [kit.object] + [kit.lods[level] for level in sorted(kit.lods)], strict=True):
        mesh = model.data
        names = [material.name for material in mesh.materials]
        if lacking := [name for name in order if name not in names]:
            raise SystemExit(f"{model.name} has lost {lacking}, and the finishes after them would move up")
        order = list(order) + [name for name in names if name not in order]
        materials = {material.name: material for material in mesh.materials}
        for polygon in mesh.polygons:
            polygon.material_index = order.index(names[polygon.material_index])
        for index, name in enumerate(order):
            mesh.materials[index] = materials[name]
        # An importer may number them in the order in which the faces come.
        faces = bmesh.new()
        faces.from_mesh(mesh)
        faces.faces.sort(key=lambda face: face.material_index)
        faces.to_mesh(mesh)
        faces.free()
    kit.meta["slots"] = [material.name for material in kit.object.data.materials]


def main(argv):
    root = HERE.parents[1]
    options = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    options.add_argument("--kit", type=Path, default=root / "Tools/Blender/frontrooms_kit")
    options.add_argument("--out", type=Path, default=root / "Migration/Unreal/SourceArt")
    options.add_argument("--preview", type=Path)
    options.add_argument("names", nargs="+")
    options = options.parse_args(argv)
    sys.path[:0] = [str(options.kit), str(options.kit / "assets"), str(HERE)]
    sys.dont_write_bytecode = True
    import kitlib
    out = options.out / MODELS
    out.mkdir(parents=True, exist_ok=True)

    def built(name, build, angle, orders=()):
        kit = kitlib.Kit(name)
        build(kit)
        kit.finish(angle)
        if orders:
            number(kit, orders)
        return kit

    for script in options.names:
        module = importlib.import_module(script)
        angle = getattr(module, "SMOOTH_ANGLE", 35.0)
        plain = built(module.NAME, module.build, angle)
        before = plain.meta["triangles"]
        if options.preview:
            plain.preview(str(options.preview / (module.NAME + "_unity")), samples=32)
        # As many levels as Unity has, because the runtime finds them by name. The first below this one is Unity's nearest.
        levels = json.loads((root / MODELS / (module.NAME + ".json")).read_text(encoding="utf-8"))
        for name, source, builder in ANEW.get(script, ((module.NAME, None, None),)):
            anew = importlib.import_module(source) if source else None
            undo = refine(kitlib) if getattr(anew, "REFINE", True) else lambda: None
            kit = built(name, getattr(anew, builder), getattr(anew, "SMOOTH_ANGLE", angle), anew.SLOTS[name]) if anew else built(name, module.build, angle)
            undo()
            fine = kit.meta["triangles"]
            kit.make_lods(tuple(share * before / fine for share, key in ((1, "trianglesLod1"), (.4, "trianglesLod2")) if levels.get(key)))
            kit.export(str(out / (name + ".fbx")), str(out / (name + ".json")))
            if options.preview:
                kit.preview(str(options.preview / name), samples=32)
            print(f"[props] {name}: {fine} triangles, Unity {before}, levels {kit.meta.get('trianglesLod1')}, {kit.meta.get('trianglesLod2')}, slots {kit.meta['slots']}")


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
