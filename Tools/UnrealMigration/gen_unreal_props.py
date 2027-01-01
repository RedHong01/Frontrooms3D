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
import ast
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
# These come in several forms each, the first under Unity's name.
for _script, _kit, _forms in (("crt_monitor", "Kit_CRTMonitor", "ABC"), ("pc_desktop", "Kit_PCDesktop", "ABC"), ("keyboard", "Kit_Keyboard", "AB"), ("mouse", "Kit_Mouse", "AB"),
                               ("paper_stack", "Kit_PaperStack", "ABC"), ("trash_bin", "Kit_TrashBin", "AB")):
    _names = [_kit + ("" if _form == "A" else "__" + _form) for _form in _forms]
    ANEW[_script] = tuple((_name, "unreal_desktop" if _script in ("paper_stack", "trash_bin") else "unreal_computers", "build" + _name[3:]) for _name in _names)
for _tail, _forms in (("", "ABCD"), ("_LidOff", "AB"), ("_Stack3", "ABC"), ("_Stack5", "ABC"), ("_Sagging", "ABC"), ("_Plain", "AB"), ("_FlatBundle", "A")):
    _names = ["Kit_RecordsCarton" + _tail + ("" if _form == "A" else "__" + _form) for _form in _forms]
    ANEW["structures_records_carton" + {"_LidOff": "_lid_off", "_FlatBundle": "_flat_bundle"}.get(_tail, _tail.lower())] = tuple((_name, "unreal_records_cartons", "build" + _name[3:]) for _name in _names)
# A module beside this one may name what it builds: MODELS = {"vending_machine": ("Kit_VendingMachine", "AB")}, with build_VendingMachine(kit)
# and build_VendingMachine__B(kit). Its SLOTS (finishes of each level, in Unity's order) and VARIANTS (other colours) are optional.
for _file in sorted(HERE.glob("unreal_*.py")):
    for _node in ast.parse(_file.read_text(encoding="utf-8")).body:
        if isinstance(_node, ast.Assign) and getattr(_node.targets[0], "id", "") == "MODELS":
            for _script, (_kit, _forms) in ast.literal_eval(_node.value).items():
                _names = [_kit + ("" if _form == "A" else "__" + _form) for _form in _forms]
                ANEW[_script] = tuple((_name, _file.stem, "build" + _name[3:]) for _name in _names)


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


def refine(kitlib, gentle=False):
    """gentle: for what Unity has carved finely already."""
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
        return tube(self, eased(points, Vector) if len(points) > 2 and not gentle else points, radius, slot, verts=verts if gentle else max(verts, 10), **more)

    Kit.box, Kit.cylinder, Kit.lathe, Kit.tube = fine_box, fine_cylinder, fine_lathe, fine_tube
    return lambda: (setattr(Kit, "box", box), setattr(Kit, "cylinder", cylinder), setattr(Kit, "lathe", lathe), setattr(Kit, "tube", tube))


def complete(name, kit, levels):
    """The runtime finds the levels by name, so there are as many as Unity has."""
    wanted = sum(bool(levels.get(key)) for key in ("trianglesLod1", "trianglesLod2"))
    if len(kit.lods) != wanted:
        raise SystemExit(f"{name} has {1 + len(kit.lods)} levels, Unity's model {1 + wanted}")


def unity_order(slots):
    """Unity's finishes, each also in its used version: an order for number() that asks for none of them."""
    import unreal_wear as wear
    return Order(name for slot in slots for name in ((slot, slot + "_Worn") if slot in wear.WORN else (slot,)))


class Order(tuple):
    """Finishes in their order; a model need not have them all."""


def number(kit, orders):
    """The title's scenes give every level of a model its finishes by number, so those keep theirs and new ones follow."""
    import bmesh
    models = [kit.object] + [kit.lods[level] for level in sorted(kit.lods)]
    loose = isinstance(orders, Order)
    for order, model in zip([orders] * len(models) if loose else orders, models, strict=True):
        mesh = model.data
        names = [material.name for material in mesh.materials]
        if loose: order = [name for name in order if name in names]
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


# What people do with a part, by the words in its name.
PRESSED = ("handle", "pull", "knob", "button", "lever", "latch", "grip", "switch", "paddle", "pusher", "thumb", "receiver", "handset", "arm pad", "armrest", "lid", "crank")
AIRY = ("vent", "louvre", "grille", "fan", "perforat")


def used(name, module, slots, far, form="A", gentle=False):
    """Unity's own model as a thing that was used for years: rounder near by, and every part knows its edges and what people do with it
    (unreal_wear.py). From farther away it is Unity's nearest level, which is light enough and loses no panel."""
    import copy
    import bpy
    import kitlib
    import unreal_lived
    import unreal_wear as wear
    kit = kitlib.Kit(name)
    keep = []
    own = {key: value for key, value in kit.__dict__.items() if callable(value)}
    for near in (True, False) if far else (True,):
        # What a script hangs on the kit's own steps (the way the grain runs) counts once, not once for each level.
        for key in [key for key, value in kit.__dict__.items() if callable(value) and key not in own]: del kit.__dict__[key]
        kit.__dict__.update(own)
        undo = refine(kitlib, gentle) if near else lambda: None
        before, data = list(kit.parts), copy.deepcopy(kit.meta)
        module.build(kit)
        undo()
        if not near: kit.meta = data                     # stands, anchors and collision were noted the first time
        heavy = sum(len(p.vertices) - 2 for part in kit.parts if part not in before for p in part.data.polygons) > 1200
        for part in [p for p in kit.parts if p not in before]:
            # Parts that Unity draws only from afar are marked on their faces, or list their levels.
            marks = next((a for a in part.data.attributes if a.domain == "FACE" and a.data_type == "INT" and a.name.startswith("fr_")), None)
            value = marks.data[0].value if marks and len(marks.data) else 0
            if marks: part.data.attributes.remove(marks)
            if value == 2 or "0" not in str(part.get("fr_lods", "0")):
                kit.parts.remove(part)
                continue
            part["fr_lods"] = "0" if near else far
            if not near and heavy: part["fr_wear"] = False          # no frames on what is only seen from afar, where they would double it
            words = part.name.lower()
            part["fr_kind"] = wear.TOUCHED if any(w in words for w in PRESSED) else wear.VENT if any(w in words for w in AIRY) else wear.PLAIN
            keep.append(part)
            for k, material in enumerate(part.data.materials):
                if material.name in wear.WORN: part.data.materials[k] = kit._material(wear.worn(material.name))
    kit.__dict__.pop("make_lod1", None)
    lay = kit._uv_metres

    def laid(part):
        """Which way the grain runs follows from the finish's plain name."""
        materials = part.data.materials
        finish = materials[0] if len(materials) else None
        if finish and finish.name.split(".")[0].endswith("_Worn"):
            materials[0] = kit._material(finish.name.split(".")[0][:-len("_Worn")])
            lay(part)
            wear.along(part, materials[0].name.split(".")[0])
            materials[0] = finish
        else: lay(part)

    kit._uv_metres = laid
    unreal_lived.lived(kit, module.__name__, form, far)
    bpy.context.view_layer.update()
    if max((part.matrix_world @ v.co).z for part in kit.parts for v in part.data.vertices) > .55:
        for part in kit.parts: part["fr_stands"] = True
    wear.use(kit)
    return kit, tuple(tuple(slot + "_Worn" if slot in wear.WORN else slot for slot in slots) for _ in range(1 + len(far)))


def main(argv):
    root = HERE.parents[1]
    options = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    options.add_argument("--kit", type=Path, default=root / "Tools/Blender/frontrooms_kit")
    options.add_argument("--out", type=Path, default=root / "Migration/Unreal/SourceArt")
    options.add_argument("--preview", type=Path)
    options.add_argument("--used", action="store_true", help="Unity's own models with the wear of years (not for the ones built anew)")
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
        if script not in ANEW and options.used:
            far = "".join(k for k in "12" if levels.get("trianglesLod" + k)) if levels.get("trianglesLod1") else ""
            import unreal_lived
            import unreal_wear as wear
            for form in unreal_lived.FORMS.get(script, "A"):
                name = module.NAME if form == "A" else f"{module.NAME}__{form}"
                kit, orders = used(name, module, levels["slots"], far[:1], form)
                kit.finish(max(angle, 28.))
                if kit.meta["triangles"] > 30000:
                    kit, orders = used(name, module, levels["slots"], far[:1], form, True)
                    kit.finish(max(angle, 28.))
                number(kit, orders)
                if len(far) > 1:
                    # The farthest level comes from the one before it.
                    near, count = kit.object, kit.meta["triangles"]
                    kit.object = kit.lods[1]
                    kit.meta["triangles"] = sum(len(p.vertices) - 2 for p in kit.object.data.polygons)
                    kit.lods[2] = kit._decimated(min(.9, levels["trianglesLod2"] / max(levels["trianglesLod1"], 1) * (.9 if levels["trianglesLod2"] == levels["trianglesLod1"] else 1.)), 2)
                    kit.object, kit.meta["triangles"] = near, count
                kit.make_lods(None)
                complete(name, kit, levels)
                kit.export(str(out / (name + ".fbx")), str(out / (name + ".json")))
                for variant, remap in getattr(module, "VARIANTS", {}).items() if form == "A" else ():
                    swaps = [(wear.worn(a) if a in wear.WORN else a, wear.worn(b) if b in wear.WORN else b) for a, b in remap.items()]
                    for old, new in swaps: kit.set_slot(old, new)
                    kit.export(str(out / (variant + ".fbx")), str(out / (variant + ".json")), name=variant)
                    for old, new in swaps: kit.set_slot(new, old)
                print(f"[props] {name}: {kit.meta['triangles']} triangles, Unity {before}, levels {kit.meta.get('trianglesLod1')}, {kit.meta.get('trianglesLod2')}, slots {kit.meta['slots']}, variants {list(getattr(module, 'VARIANTS', {})) if form == 'A' else []}")
            continue
        for name, source, builder in ANEW.get(script, ((module.NAME, None, None),)):
            anew = importlib.import_module(source) if source else None
            undo = refine(kitlib) if getattr(anew, "REFINE", True) else lambda: None
            kit = built(name, getattr(anew, builder), getattr(anew, "SMOOTH_ANGLE", angle), getattr(anew, "SLOTS", {}).get(name) or unity_order(levels["slots"])) if anew else built(name, module.build, angle)
            undo()
            fine = kit.meta["triangles"]
            kit.make_lods(tuple(share * before / fine for share, key in ((1, "trianglesLod1"), (.4, "trianglesLod2")) if levels.get(key)))
            complete(name, kit, levels)
            kit.export(str(out / (name + ".fbx")), str(out / (name + ".json")))
            if options.preview:
                kit.preview(str(options.preview / name), samples=32)
            for variant, remap in getattr(anew, "VARIANTS", {}).get(name, {}).items():
                for old, new in remap.items(): kit.set_slot(old, new)
                kit.export(str(out / (variant + ".fbx")), str(out / (variant + ".json")), name=variant)
                for old, new in remap.items(): kit.set_slot(new, old)
            print(f"[props] {name}: {fine} triangles, Unity {before}, levels {kit.meta.get('trianglesLod1')}, {kit.meta.get('trianglesLod2')}, slots {kit.meta['slots']}")


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
