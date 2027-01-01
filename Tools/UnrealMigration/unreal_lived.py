"""What people leave on the furniture of an office, for the Unreal build only: sheets pinned to a partition, a notice under a magnet, a
card that fell out of its holder, a drawer that hangs a little crooked. A model that stands in rows gets two or three of these looks, and
FrontRoomsPropForms picks one by place. Its size, its collision and its anchors stay Unity's, and no drawer looks open.

lived(kit, script, form, far) goes between the parts and their wear (gen_unreal_props.py --used).
"""
import math

import bpy
from mathutils import Matrix, Vector

import unreal_shapes as s
from unreal_computers import paper
from unreal_wear import LABEL, NOTE, PAGE, PLAIN, own, worn

FORMS = {"filing_cabinet": "ABC", "structures_lateral_file_4": "ABC", "structures_lateral_file_5": "AB", "structures_lateral_file_2": "AB",
         "cubicle_panel_short": "ABC", "cubicle_panel": "AB", "outlet_panel_powered": "AB", "structures_panel_freestanding_1350": "AB",
         "structures_panel_freestanding_1650": "AB", "copier": "AB", "water_cooler": "AB"}
MEMO = (.170, .220)                                     # a sheet on a door; what is on it is a letter's, a little smaller
ON_DRAWER = ("drawer face", "drawer front", "pull", "finger recess", "card holder", "file label card", "label holder", "label card", "lock", "keyway")


def box(part):
    """A part's bounds."""
    points = [part.matrix_world @ v.co for v in part.data.vertices]
    return [Vector([f(p[i] for p in points) for i in range(3)]) for f in (min, max)]


def called(kit, *starts):
    return [p for p in kit.parts if p.name.startswith(starts)]


def move(part, by):
    """Moves what a part is made of; where it says it stands stays as it was."""
    at = part.matrix_world
    part.data.transform(at.inverted() @ by @ at)


def drawers(kit):
    """The drawers from the lowest up: the parts of each, for all levels."""
    lows = sorted({round(box(p)[0].z, 3) for p in called(kit, "drawer face", "drawer front")})
    lows = [z for i, z in enumerate(lows) if not i or z - lows[i - 1] > .05]
    rows = [[] for _ in lows]
    for part in called(kit, *ON_DRAWER):
        low, high = box(part)
        k = sum((low.z + high.z) / 2. > z for z in lows) - 1
        top = lows[k] + (lows[1] - lows[0] if len(lows) > 1 else .4)
        if k >= 0 and (low.z + high.z) / 2. < top: rows[k].append(part)
    return rows


def crooked(row, out, roll):
    """A drawer that was pushed shut with a hip: out metres of it still show, and it hangs roll degrees askew."""
    lo, hi = [Vector([f(v) for v in zip(*ends)]) for f, ends in ((min, [box(p)[0] for p in row]), (max, [box(p)[1] for p in row]))]
    mid = (lo + hi) / 2.
    by = Matrix.Translation((0., -out, 0.)) @ Matrix.Translation(mid) @ Matrix.Rotation(math.radians(roll), 4, "Y") @ Matrix.Translation(-mid)
    for part in row: move(part, by)


def lived(kit, script, form, far):
    if script not in FORMS: return
    bpy.context.view_layer.update()                     # where every part stands
    white, levels = worn("Prop_PlasticWhite"), [("0", 0)] + ([(far, 2)] if far else [])
    count = [0]

    def sheet(name, plane, at, size, turn, kind, curl, out=.0004):
        """A sheet at every level; what hangs far away is flat."""
        count[0] += 1
        for lods, lv in levels: paper(kit, name, plane, at, size, turn, white, lods, lv, kind, own(script + name + form, count[0]), curl if lv == 0 else 0., out, 1.27 if size == MEMO else .6 if kind == NOTE else 1.)

    def knob(name, plane, at, slot, radius, high):
        """A magnet or the head of a pin."""
        rings = [[plane(u, v, w) for u, v in s.circle(r, 12, at)] for r, w in ((radius * .86, high), (radius, high * .72), (radius, 0.))]
        s.Body().rings(rings).fill(s.circle(radius * .86, 12, at), [], plane, high).made(kit, name, slot, "0", wear=False)

    def memo(plane, x, z, turn, curl, slot, pin=False, size=MEMO):
        """A sheet that one pin or one magnet holds at its upper edge."""
        w, h = size
        sheet("memo", plane, (x, z), size, turn, PAGE, curl)
        c, s_ = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        u, v = .07 * w, h / 2. - (.012 if pin else .024)
        knob("pin" if pin else "magnet", plane, (x + u * c - v * s_, z + u * s_ + v * c), slot, .0052 if pin else .0125, .0065)

    if "file" in script or script == "filing_cabinet":
        rows, black = drawers(kit), worn("Prop_SteelBlack")
        faces = called(kit, "drawer face", "drawer front")
        front = s.front(min(box(p)[0].y for p in faces))
        mids = [sum(box(next(p for p in row if p.name.startswith(("drawer face", "drawer front"))))[i].z for i in (0, 1)) / 2. for row in rows]
        half = max(box(p)[1].x for p in faces)
        narrow, last = half < .3, len(rows) - 1
        if narrow:
            sides = called(kit, "case wrapper")
            right, left = s.right(max(box(p)[1].x for p in sides)), s.left(min(box(p)[0].x for p in sides))
            if form == "B":
                memo(right, -.030, 1.020, 1.6, .013, black)
                sheet("note", front, (.105, mids[2] - .020), (.0762, .0762), -3., NOTE, .010)
                crooked(rows[1], .0035, .24)
            if form == "C":
                memo(left, .060, .985, -2.2, .016, black)
                crooked(rows[last], .0050, -.20)
                crooked(rows[0], .0022, .10)
        else:
            if form == "B":
                memo(front, -.265, mids[last - 1], -1.8, .012, black)
                crooked(rows[0], .0040, .10)
            if form == "C":
                memo(front, .300, mids[last] - .004, 2.4, .015, black)
                sheet("note", front, (-.120, mids[last - 1] + .050), (.0762, .0762), 4., NOTE, .012)
                crooked(rows[1], .0052, -.09)
        if form != "A":
            # One card fell out, or was taken to another cabinet.
            row = rows[{"B": 0, "C": 1}[form]]
            for part in [p for p in row if p.name.startswith(("file label card", "label card"))]: kit.parts.remove(part)
    elif "panel" in script:
        cloth = [p for p in kit.parts if any("Fabric" in m.name for m in p.data.materials)]
        ends = [box(p) for p in cloth]
        ahead, behind = s.front(min(a.y for a, _ in ends)), s.back(max(b.y for _, b in ends))
        half, high, black = max(b.x for _, b in ends), max(b.z for _, b in ends), worn("Prop_PlasticBlack")
        letter, z = (.216, .279), high - .30
        if form == "B":
            memo(ahead, -half * .46, z, 1.4, .020, black, True, letter)
            memo(ahead, half * .34, z + .035, -2.2, .026, black, True, letter)
            sheet("note", ahead, (half * .36, z - .175), (.0762, .0762), -5., NOTE, .012)
            memo(behind, half * .30, z - .020, 1.9, .018, black, True, letter)
        if form == "C":
            memo(behind, -half * .32, z + .020, -1.6, .024, black, True, letter)
            sheet("note", behind, (half * .30, z + .060), (.0762, .0762), 3., NOTE, .013)
            sheet("note", behind, (half * .58, z + .020), (.0762, .0762), -4., NOTE, .009)
            memo(ahead, half * .22, z - .010, 2.6, .022, black, True, letter)
    elif script == "copier" and form == "B":
        door, console = called(kit, "front door")[0], called(kit, "console bumper")[0]
        face = s.front(box(door)[0].y)
        low, high = box(door)
        x, z = low.x + .175, (low.z + high.z) / 2. - .010
        sheet("memo", face, (x, z), MEMO, -1.2, PAGE, .004)
        for u in (-1., 1.): sheet("tape", face, (x + u * .070, z + .106), (.019, .034), 8. * u, LABEL, 0., .0011)
        sheet("note", face, (high.x - .070, high.z - .085), (.0762, .0762), 4., NOTE, .011)
    elif script == "water_cooler" and form == "B":
        shell = called(kit, "cabinet")[0]
        sheet("note", s.front(box(shell)[0].y), (-.088, .520), (.0762, .0762), 5., NOTE, .012)
