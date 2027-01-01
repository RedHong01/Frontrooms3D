"""Chairs for those who wait, for the Unreal build only: the contract guest chair on a chrome sled, and two or three seats on one beam.

Their steel is Unity's own, which was carved from catalogues of 1986 to 1992 with its welds and bolts (Tools/Blender/frontrooms_kit/assets/
{guest_chair_sled,tandem_beam,tandem_beam_table}.py); here it learns where its edges are, so that they wear. The vinyl is new: covers with a
border and a cord in the seams, pulled tight over foam, creased where people sat, one of them mended with tape.

Blender axes: a person sits facing -y, z up, the origin on the floor.
"""
import copy
import importlib
import math

import bpy
from mathutils import Vector

import kitlib
import unreal_shapes as s
from unreal_computers import paper
from unreal_seats_cloth import bolt, bowed, cord, crease, even, folds, inward, mend, pad, rough, use
from unreal_wear import REACH, TAG, WORN, own, worn

MODELS = {"guest_chair_sled": ("Kit_GuestChairSled", "AB"), "tandem_beam": ("Kit_TandemBeam3", "A"), "tandem_beam_table": ("Kit_TandemBeam2Table", "A")}
SMOOTH_ANGLE, REFINE = 46., False
VARIANTS = {"Kit_GuestChairSled": {"Kit_GuestChairSled_Burgundy": {"Prop_VinylTeal": "Prop_VinylBurgundy"}},
            "Kit_TandemBeam3": {"Kit_TandemBeam3_Navy": {"Prop_VinylSlate": "Prop_VinylNavy"}, "Kit_TandemBeam3_Charcoal": {"Prop_VinylSlate": "Prop_VinylCharcoal"}},
            "Kit_TandemBeam2Table": {"Kit_TandemBeam2Table_Navy": {"Prop_VinylSlate": "Prop_VinylNavy"}, "Kit_TandemBeam2Table_Charcoal": {"Prop_VinylSlate": "Prop_VinylCharcoal"}}}


def steel(kit, script, gone):
    """The hard parts of Unity's own model, each with the levels it has there, in finishes that wear. gone: the parts that are made anew."""
    mine, meta = list(kit.parts), copy.deepcopy(kit.meta)
    importlib.import_module(script).build(kit)
    kit.meta = meta
    for name in ("make_lod1", "make_lods"): kit.__dict__.pop(name, None)
    for part in [p for p in kit.parts if p not in mine]:
        if part.name.startswith(gone):
            kit.parts.remove(part)
            bpy.data.objects.remove(part)
            continue
        for k, material in enumerate(part.data.materials):
            if material.name in WORN: part.data.materials[k] = kit._material(worn(material.name))
        part["fr_wear"] = "0" in str(part.get("fr_lods", "0")) and len(part.data.polygons) < 160 and any(m.name.endswith("_Worn") for m in part.data.materials)
        part["fr_stands"] = True
        if part.name.startswith("t-mould"):
            # The table's edge strip lay in one plane with its top.
            mid = sum(v.co.z for v in part.data.vertices) / len(part.data.vertices)
            for v in part.data.vertices: v.co.z = mid + (v.co.z - mid) * .985


def slab(kit, name, vinyl, place, plan, thick, crown, sat, seed, lv, lods, number, fall=0., lower=True, bow=0., tape=None, fine=14):
    """A vinyl cushion with a border. plan: bowed()'s values; fall: how far its front edge rolls down; tape: (u, half a length) of a mend in front; fine: how many cells."""
    cells, wide = (fine, 7, 2)[lv], .0160 if fine > 16 else .0200
    outline = even(bowed(*plan), 4 * cells)
    half = plan[2] / 2.
    lines = folds(seed, 7, (-.15, -half * .6, .15, half * .7), (.09, .20), (wide, wide + .006), (.0030, .0050), lean=(40., 140.)) + folds(seed + 30, 5, (-.20, -half * .8, .20, half * .8), (.06, .11), (wide - .002, wide + .002), (.0020, .0038)) if lv == 0 else []
    roll = lambda v: fall * max(0., (-v - half + .085) / .085) ** 2

    def put(u, v, w):
        return place(u, v, w - roll(v) * max(0., min(1., w / thick)) + bow * u * u)

    def height(u, v, d):
        w = thick - .0012 + crown * (1. - (1. - min(d / .075, 1.)) ** 2.5)
        for a, b, wide, long_, deep in sat: w -= deep * math.exp(-((u - a) / wide) ** 2 - ((v - b) / long_) ** 2) * min(1., d / .05)
        return w + (.0016 * rough(u, v, 10., seed * .1) * min(1., d / .05) - crease(u, v, lines) * min(1., d / .025) if lv == 0 else 0.)

    side = [(.0100, -.0050, (REACH, 0.)), (.0022, .0020, (REACH, .0015)), (-.0022, .18 * thick + .002, None), (-.0038, .45 * thick, None), (-.0030, .75 * thick, None), (-.0006, thick - .0040, (REACH, .0020)), (.0014, thick - .0012, (REACH, 0.))] if lv == 0 else \
        [(.0040, -.0010, (REACH, 0.)), (-.0030, .5 * thick, None), (.0014, thick - .0012, (REACH, 0.))]
    pad(kit, name, vinyl, put, outline, side, ((.0050, .0130, .0300), (.0120, .0320), ())[lv], height, cells, lods, number=number, sides=(lambda t, p: .0016 * rough(p.x, p.y, 17., seed * .3)) if lv == 0 else None, pucker=(.0030, 0., 0.)[lv], seed=seed * .1 + 1.)
    if lv < 2:
        out = (place(0., 0., .01) - place(0., 0., 0.)).normalized()
        for w in ((thick + .0002, .0030) if lower else (thick + .0002,))[:2 if lv == 0 else 1]: cord(kit, name + " cord", vinyl, [put(p.x, p.y, w) for p in inward(outline, -.0006)], .0032, (4, 3)[lv], out, lods, number)
    if tape and lv < 2: mend(kit, put, height, outline, thick, tape[0], tape[1], lv, lods, own("tape", seed))
    return height


def shell(kit, place, plan, depth, lv, lods, number, screws=(), groove=.0015, fine=11):
    """The hard back of a back: a lip round the pad, which also closes it behind, a round edge, a pressed line, and screws in hollows."""
    cells = (fine, 6, 2)[lv]
    behind = lambda u, v, w: place(-u, v, -w)
    line = even(bowed(*plan), 4 * cells)
    lip = [(.0300, -.0030, None), (.0080, -.0035, None), (.0030, -.0075, None), (.0002, -.0068, (.0006, REACH)), *([(-.0006, -.0030, None)] if depth > .006 else []), (-.0004, max(-.0052, depth - .0070), None), (.0030, depth - .0018, None), (.0090, depth, None)]
    face = lambda u, v, d: depth + .0022 * min(1., d / .08) - groove * (1. if d > .0155 else 0.)
    if lv == 0: pad(kit, "back shell", worn("Prop_PlasticBlack"), behind, line, lip, (.0140, .0154, .0190, .0320), face, cells, lods, number=number, marks=lambda d: (.0009 if .012 < d < .0150 else REACH, .0008 if .0150 <= d < .021 else REACH))
    else: pad(kit, "back shell", worn("Prop_PlasticBlack"), behind, line, [lip[0], lip[1], lip[3], lip[-3], lip[-1]] if lv == 1 else [lip[0], lip[3], lip[-1]], (), face, cells, lods, number=number)
    if lv == 0:
        for u, v in screws: bolt(kit, "shell screw", "Prop_Chrome", behind(u, v, face(u, v, .05) - .0002), behind(0., 0., 1.) - behind(0., 0., 0.), .0044, lods, False, .0020)


# ---------------------------------------------------------------- on a sled
def sled(kit, form):
    use(kit)
    data = s.dress(kit, "Kit_GuestChairSled")
    steel(kit, "guest_chair_sled", ("seat pan", "seat pad", "back pad", "back shell", "back slab"))
    kitlib.register_slot("Prop_VinylTeal", (.03, .12, .13), .45)
    kitlib.register_slot("Prop_VinylBurgundy", (.11, .02, .03), .45)
    vinyl, shift = "Prop_VinylTeal", "AB".index(form)
    a, b = math.radians(3.), math.radians(10.)
    seat = lambda u, v, w=0.: Vector((u, -.0325 + v * math.cos(a) + w * math.sin(a), .3608 - v * math.sin(a) + w * math.cos(a)))
    back = lambda u, v, w=0.: Vector((u, .2329 + v * math.sin(b) - w * math.cos(b), .6783 + v * math.cos(b) + w * math.sin(b)))
    for lv in (0, 1, 2):
        lods = str(lv)
        plan = (.4680, .4560, .4300, (.044, .040, .040, .044), (.0040, .0020, .0020))
        if lv < 2:
            down = lambda u, v, w: seat(-u, v, -w)
            cells = (12, 5)[lv]
            lip = [(.0080, -.0090, None), (.0030, -.0140, None), (.0002, -.0134, (.0006, REACH)), (-.0004, -.0080, None), (.0020, -.0015, None), (.0080, .0000, None)]
            pad(kit, "seat pan", worn("Prop_PlasticBlack"), down, even(bowed(*plan), 4 * cells), lip if lv == 0 else [lip[0], lip[2], lip[5]], ((.0120, .0135, .0220, .0235), ())[lv], lambda u, v, d: .0004 - (.0016 if .0128 < d < .0228 else 0.), cells, lods, number=own("pan", 0))
        sat = (((-.075, -.01, .090, .140, .0095), (.075, -.01, .090, .140, .0090), (0., .02, .15, .14, .0040)), ((-.060, -.02, .100, .150, .0150), (.085, .00, .085, .130, .0100), (-.01, .03, .16, .14, .0050)))[shift]
        slab(kit, "seat pad", vinyl, lambda u, v, w: seat(u, v, w + .0130), (.4820, .4700, .4420, (.050, .044, .044, .050), (.0060, .0020, .0020)), .0560, .0160, sat, 400 + shift, lv, lods, own("vinyl", 2 * shift), .0240, tape=(.1250, .0420) if form == "B" else None, fine=22)
        shell(kit, lambda u, v, w: back(u, v, w), (.4720, .4760, .3060, (.052, .054, .054, .052), (.0020, .0010, .0040)), .0120, lv, lods, own("shell", 0), fine=16)
        slab(kit, "back pad", vinyl, lambda u, v, w: back(u, v, w + .0060), (.4600, .4640, .2960, (.048, .050, .050, .048), (.0020, .0010, .0040)), .0370, .0140, ((0., -.01, .13, .09, .0040),), 420 + shift, lv, lods, own("vinyl", 1 + 2 * shift), lower=False, bow=.03, fine=18)
        if lv == 2:
            # From afar too, something carries the seat and the back.
            for y, z in ((-.2570, .3470), (.2530, .3260)): s.cable(kit, "cross tube", "Prop_Chrome", [(-.279, y, z), (.279, y, z)], .0110, 4, lods)
            for x in (-.150, .150): s.cable(kit, "upright", "Prop_Chrome", [(x, .2530, .3260), (x, .2700, .6600)], .0110, 4, lods)
        if lv == 0: paper(kit, "chair tag", lambda u, v, w=0.: seat(-u, v, -.0004 - w), (.130, .130), (.034, .013), 90., worn("Prop_PlasticWhite"), lods, 1, TAG, own("chair tag", shift))
    for part in kit.parts:
        if "pad" not in part.name and "tape" not in part.name: part["fr_stands"] = True
    s.fits(kit, data)


# ---------------------------------------------------------------- on a beam
def beam(kit, base, script, seats, mended):
    """seats: (Unity's x, how sat)."""
    use(kit)
    data = s.dress(kit, base)
    steel(kit, script, ("seat pan", "seat cushion", "cushion lod2", "back pad", "back shell", "shell screw", "back lod2"))
    for name, look in (("Slate", (.07, .09, .12)), ("Navy", (.02, .03, .08)), ("Charcoal", (.05, .05, .05))): kitlib.register_slot("Prop_Vinyl" + name, look, .45)
    kitlib.register_slot("Prop_Chrome", (.8, .8, .8), .12)
    vinyl = "Prop_VinylSlate"
    r, few = math.radians(12.), len(seats) < 3
    for k, (ux, deep) in enumerate(seats):
        x0 = -ux
        seat = lambda u, v, w=0., x0=x0: Vector((x0 + u, -.0550 + v, .3570 + w))
        # The middle of the shell's rear face, as the steel was made for it.
        mid = Vector((x0, .3150 - .1760 * math.sin(r), .8300 - .1760 * math.cos(r)))
        back = lambda u, v, w=0., mid=mid: mid + Vector((u, v * math.sin(r) - w * math.cos(r), v * math.cos(r) + w * math.sin(r)))
        for lv in (0, 1, 2):
            lods = str(lv)
            if lv < 2:
                down = lambda u, v, w: seat(-u, v, -w)
                cells = (11, 5)[lv]
                lip = [(.0300, .0030, None), (.0090, .0030, None), (.0035, -.0020, None), (.0002, -.0014, (.0006, REACH)), (-.0006, .0040, None), (.0022, .0105, None), (.0100, .0120, None)]
                pad(kit, "seat pan", worn("Prop_PlasticBlack"), down, even(bowed(.5040, .5000, .4740, (.046, .038, .038, .046), (.0020, .0010, .0010)), 4 * cells), lip if lv == 0 else [lip[0], lip[1], lip[3], lip[6]], ((.0140, .0155, .0250, .0265), ())[lv], lambda u, v, d: .0122 - (.0016 if .0148 < d < .0258 else 0.), cells, lods, number=own("pan", k))
            sat = ((-.080, .00, .095, .145, deep * 1.5), (.075, .01, .095, .145, deep * 1.4), (0., .02, .16, .15, deep * .6))
            slab(kit, "seat cushion", vinyl, lambda u, v, w: seat(u, v, w), (.4960, .4920, .4640, (.046, .038, .038, .046), (.0040, .0015, .0015)), .0620, .0165, sat, 440 + 3 * k, lv, lods, own("vinyl", 2 * k), .0260, lower=False, tape=(-.1300, .0480) if k == mended else None, fine=18 if few else 14)
            shell(kit, back, (.5060, .5060, .3460, (.064, .050, .050, .064), (.0020, .0010, .0030)), .0000, lv, lods, own("shell", k), ((-.190, -.115), (.190, -.115), (.190, .115), (-.190, .115)), fine=16 if few else 11)
            slab(kit, "back pad", vinyl, lambda u, v, w: back(u, v, w + .0100), (.4920, .4920, .3320, (.056, .044, .044, .056), (.0020, .0010, .0030)), .0480, .0150, ((0., -.02, .13, .10, .0045),), 460 + 3 * k, lv, lods, own("vinyl", 1 + 2 * k), lower=False, bow=.02, fine=18 if few else 14)
    for part in kit.parts:
        if "pad" not in part.name and "cushion" not in part.name and "tape" not in part.name: part["fr_stands"] = True
    s.fits(kit, data)


def build_GuestChairSled(kit): sled(kit, "A")
def build_GuestChairSled__B(kit): sled(kit, "B")
def build_TandemBeam3(kit): beam(kit, "Kit_TandemBeam3", "tandem_beam", ((-.65, .0070), (0., .0160), (.65, .0060)), 2)
def build_TandemBeam2Table(kit): beam(kit, "Kit_TandemBeam2Table", "tandem_beam_table", ((0., .0070), (.65, .0060)), 0)
