"""Open shelves full of folders, for the Unreal build only: a records room's shelving of about 1985, steel posts with slots and shelves with a
folded edge, and on every shelf some sixty folders, each a thing of its own: two leaves of board, the papers between them, and the tab with
its labels that bends round in front.

What each folder is comes from unreal_storage_prints.py, which also painted the tabs. Unity's sizes, stands and collision stay
(Tools/Blender/frontrooms_kit/assets/_struct_l0.py). Blender axes: -y is the front, z up, the origin on the floor.
"""
import math
import random

import bmesh
import bpy
from mathutils import Vector

import kitlib
import unreal_shapes as s
from unreal_computers import paper
from unreal_shapes import Body, block, rounded, tell
from unreal_storage import along, bar, settle, under
from unreal_storage_files import CARD, holder, register
from unreal_storage_prints import BODY, TAB, strip, top_of
from unreal_wear import EDGES, FOLDER, TOUCHED, own, use, worn

MODELS = {"structures_mobile_shelving_3": ("Kit_MobileShelving_3", "A"), "structures_mobile_shelving_4": ("Kit_MobileShelving_4", "A"), "structures_mobile_shelving_5": ("Kit_MobileShelving_5", "A"),
          "structures_mobile_shelving_5_cartons": ("Kit_MobileShelving_5_Cartons", "A"), "structures_mobile_shelving_rail": ("Kit_MobileShelving_Rail", "A"),
          "structures_open_shelf_file": ("Kit_OpenShelfFile", "ABC"), "structures_open_shelf_file_gappy": ("Kit_OpenShelfFile_Gappy", "A"),
          "structures_open_shelf_file_double": ("Kit_OpenShelfFile_Double", "A"), "structures_open_shelf_file_double_gappy": ("Kit_OpenShelfFile_DoubleGappy", "A")}
SMOOTH_ANGLE, REFINE = 32.0, False

W, D, H, BASE, CAP, POST = .914, .305, 2.134, .076, .025, .025
LIP, SHEET = .025, .0012                                # the fold along a shelf's front, and the steel it is bent from


class Paper:
    """Faces that share a finish, gathered so that a shelf of folders is a handful of parts."""

    def __init__(self, kit, name, slot, lods, kind, numbers=1):
        self.kit, self.name, self.slot, self.lods, self.kind = kit, name, slot, lods, kind
        self.heaps, self.count = [], numbers
        for _ in range(numbers):
            mesh = bmesh.new()
            self.heaps.append((mesh, mesh.loops.layers.uv.new("UVMap")))

    def quad(self, points, uvs, towards, which=0):
        """Four points; towards: the way the face looks."""
        mesh, layer = self.heaps[which % self.count]
        a, b, c = (Vector(p) for p in points[:3])
        if (b - a).cross(c - a).dot(Vector(towards)) < 0.: points, uvs = points[::-1], uvs[::-1]
        face = mesh.faces.new([mesh.verts.new(p) for p in points])
        for loop, t in zip(face.loops, uvs): loop[layer].uv = t

    def done(self):
        for k, (mesh, _) in enumerate(self.heaps):
            if not mesh.faces: mesh.free(); continue
            tell(self.kit._new_object(self.name, mesh, self.slot, "keep", "xz"), self.lods, self.kind, own(f"{self.kit.name} {self.name}", k), wear=False)


def row(width, name, seed, holes=()):
    """What stands on a shelf from left to right: (left, thickness, folder, lean, how far it is pushed in). holes: (where, how wide)."""
    dice, folders = random.Random(seed), strip(name)
    k, x, out, lean = dice.randrange(len(folders)), .0010, [], 0.
    holes = sorted((a * width, b) for a, b in holes)
    while True:
        f = folders[k % len(folders)]
        t = f["end"] - f["at"]
        if holes and x > holes[0][0]:
            # Something was taken out, and its neighbour fell over into the gap.
            x += holes.pop(0)[1]
            lean = -dice.uniform(.075, .135)
        if x + t > width - .0008: break
        r = dice.random()
        deep = abs(dice.gauss(0., .0016)) if r < .80 else dice.uniform(.002, .008) if r < .96 else dice.uniform(.008, .020)
        out.append([x, t, f, lean, deep])
        lean = lean * .74 + dice.gauss(0., .0016) if abs(lean) > .012 else dice.gauss(lean * .6, .0030)
        x += t
        k += 1
    spare = width - .0008 - x
    if spare > 0. and out and not holes:
        # A full shelf is never packed tight: the rest of the room is shared out by chance.
        cuts = sorted(dice.random() for _ in out)
        for item, c in zip(out, cuts): item[0] += spare * c
    return out


def shelf_of_folders(tools, lv, plane, x0, x1, z, name, seed, deep, holes=(), flat=(), rich=2):
    """Folders on one shelf. plane(u, v, out): u from the middle, as one looks at it; x0, x1: its ends; z: the shelf; deep: how far back it goes.
    rich: 2 near the eye, 1 with fewer boards (a unit with two faces), 0 tabs before a common back (a carriage with seventy shelves)."""
    tabs, boards, papers = tools
    ahead = plane(0., 0., 1.) - plane(0., 0., 0.)
    side, up = plane(1., 0., 0.) - plane(0., 0., 0.), Vector((0., 0., 1.))
    at = lambda u, v, w: plane(x0 + u, z + v, w)
    low, top = TAB
    here = row(x1 - x0, name, seed, holes)
    for n, (x, t, f, lean, push) in enumerate(here):
        slant = lambda u, v: x + u + lean * v
        a, e0 = f["tab"], f["at"]
        uv = lambda u, v: top_of(name, e0 + u, v)
        drop = .0016 * (f["order"] * 7 % 5) / 4.        # not every maker cut them alike
        if lv == 0:
            cut, turn = min(.0045, a * .6), .0005 + .0045 * ((f["order"] * 13) % 7) / 6. * min(1., a / .010)
            front = -push if rich else -min(push, .0080)     # none may vanish behind the common back
            # The tab in front, turned a little away, and its other half that runs back beside the papers.
            tabs.quad([at(slant(0., low), low, front), at(slant(a, low + cut), low + cut, front - turn), at(slant(a, top - cut), top - cut, front - turn), at(slant(0., top), top, front)], [uv(0., low), uv(a, low + cut), uv(a, top - cut), uv(0., top)], ahead, n)
            bare = not n or here[n - 1][4] > push + .0008 or x - here[n - 1][0] - here[n - 1][1] > .0015       # does its side show
            if bare if not rich else t > .0040 or push < .003 or rich < 2: tabs.quad([at(slant(0., low), low, front), at(slant(0., top), top, front), at(slant(0., top), top, front - .0120), at(slant(0., low), low, front - .0120)], [uv(0., low), uv(0., top), uv(a, top), uv(a, low)], -side, n)
            back, rim = front - .0115, -deep
            tall = BODY - drop
            leaf = .0006
            for u, way in ((0., 1.), (t - leaf - .0001, -1.)) if rich else ():
                if t < .0045 and way < 0. or rich < 2 and way > 0.: continue
                # A leaf: its edge in front, its edge above, and what shows of it over the papers.
                foot = .001 if way < 0. else top - .004     # below, the tab hides the left one
                boards.quad([at(slant(u, foot), foot, back), at(slant(u + leaf, foot), foot, back), at(slant(u + leaf, tall), tall, back), at(slant(u, tall), tall, back)], [(0., foot), (leaf, foot), (leaf, tall), (0., tall)], ahead, n)
                if z < 1.45 and rich > 1: boards.quad([at(slant(u, tall), tall, back), at(slant(u + leaf, tall), tall, back), at(slant(u + leaf, tall), tall, rim), at(slant(u, tall), tall, rim)], [(0., 0.), (leaf, 0.), (leaf, .28), (0., .28)], up, n)
                q = u + (leaf if way > 0. else 0.)
                if rich > 1: boards.quad([at(slant(q, .205), .205, back), at(slant(q, tall), tall, back), at(slant(q, tall), tall, rim), at(slant(q, .205), .205, rim)], [(0., .205), (0., tall), (.28, tall), (.28, .205)], side * way, n)
            # The papers, a few millimetres farther in than the boards.
            if t > .0030 and rich:
                u0, u1, w = leaf + .0002, t - leaf - .0003, back - .0015 - .0030 * ((f["order"] * 5) % 4) / 3.
                high = .2155 - .0035 * ((f["order"] * 3) % 5) / 4.
                # Its front is the strip's own picture of paper between two boards, so a shelf keeps its colour from near to far.
                p, q = a + .0002, t - .0004
                tabs.quad([at(slant(u0, .001), .001, w), at(slant(u1, .001), .001, w), at(slant(u1, high), high, w), at(slant(u0, high), high, w)], [uv(p, .001), uv(q, .001), uv(q, high), uv(p, high)], ahead, n)
                if z < 1.45: papers.quad([at(slant(u0, high), high, w), at(slant(u1, high), high, w), at(slant(u1, high), high, rim), at(slant(u0, high), high, rim)], [(0., 1. - u0 - x), (0., 1. - u1 - x), (.27, 1. - u1 - x), (.27, 1. - u0 - x)], up, n)
        elif lv == 1:
            # Farther away there are no shadows between them; the faces lean out a little above instead, and catch less of the lamps.
            front, foot = -push - .0020, max(-push - .0170, -.0240)
            tabs.quad([at(slant(0., 0.), 0., foot), at(slant(t, 0.), 0., foot), at(slant(t, BODY), BODY - drop, front), at(slant(0., BODY), BODY - drop, front)], [uv(0., .0005), uv(t, .0005), uv(t, BODY), uv(0., BODY)], ahead, n)
    gap = lambda item, after: not after or after[0] - item[0] - item[1] > .012
    if lv < 2:
        # Beside a gap, and at the ends of the row, one sees a folder's whole side.
        for n, item in enumerate(here):
            x, t, f, lean, push = item
            tall, start = BODY - .0016 * (f["order"] * 7 % 5) / 4., -push - .0020 if lv else -push - .0120 if rich else min(-.0135, -min(push, .0080) - .0120)
            for u, way, open_ in ((0., -1., not n or gap(here[n - 1], item)), (t, 1., gap(item, here[n + 1] if n + 1 < len(here) else None))):
                edge = lambda v: x + u + lean * v
                w = start if way < 0. or lv else -push - .0050
                if open_: boards.quad([at(edge(.001), .001, w), at(edge(tall), tall, w), at(edge(tall), tall, -deep), at(edge(.001), .001, -deep)], [(0., .001), (0., tall), (.28, tall), (.28, .001)], side * way, n)
    if lv == 0 and rich < 2:
        # Behind the tabs there is one ground of paper's edges, and one strip above, cut where a folder is missing or leans.
        part = []
        for item, after in zip(here, here[1:] + [None]):
            part.append(item)
            if not gap(item, after) and len(part) < 11 and abs(item[3]) < .012 and abs(after[3]) < .012: continue
            a, b, lean, n = part[0][0], part[-1][0] + part[-1][1], item[3] if len(part) == 1 else 0., len(part) + int(part[0][0] * 1000.)
            lies = lambda u, v, w: at(u + lean * v, v, w)
            if rich: boards.quad([lies(a, .2100, -.0165), lies(b, .2100, -.0165), lies(b, .2370, -.0175), lies(a, .2370, -.0175)], [(a, 0.), (b, 0.), (b, .027), (a, .027)], ahead, n)
            else:
                boards.quad([lies(a, .001, -.0135), lies(b, .001, -.0135), lies(b, .2160, -.0135), lies(a, .2160, -.0135)], [(a, 0.), (b, 0.), (b, .215), (a, .215)], ahead, n)
                boards.quad([lies(a, .2160, -.0135), lies(b, .2160, -.0135), lies(b, .2370, -.0145), lies(a, .2370, -.0145)], [(a, 0.), (b, 0.), (b, .021), (a, .021)], ahead, n)
                if z < 1.45: papers.quad([lies(a, .2340, -.0140), lies(b, .2340, -.0140), lies(b, .2340, -deep), lies(a, .2340, -deep)], [(0., 1. - a), (0., 1. - b), (.27, 1. - b), (.27, 1. - a)], up, n)
            part = []
    if lv == 1:
        # Above they close to one strip of paper and board, and between two that lean apart one sees board, not the dark.
        runs, part = [], []
        for item, after in zip(here, here[1:] + [None]):
            part.append(item)
            if not gap(item, after) and len(part) < 9: continue
            runs.append(part)
            part = []
        for n, part in enumerate(runs):
            a, b = part[0][0], part[-1][0] + part[-1][1]
            boards.quad([at(a, .001, -.0245), at(b, .001, -.0245), at(b, .2280, -.0245), at(a, .2280, -.0245)], [(a, 0.), (b, 0.), (b, .227), (a, .227)], ahead, n)
            papers.quad([at(a, .2280, -.006), at(b, .2280, -.006), at(b, .2280, -deep), at(a, .2280, -deep)], [(0., 1. - a), (0., 1. - b), (.27, 1. - b), (.27, 1. - a)], up, n)
    if lv == 2 and here:
        # From afar a shelf is its picture, cut where the strip ends and where folders are missing.
        start = here[0]
        for p, q in zip(here, here[1:] + [None]):
            if q and q[2]["at"] > p[2]["at"] and q[0] - p[0] - p[1] < .012: continue
            a, b = start[0], p[0] + p[1]
            tabs.quad([at(a, 0., -.034), at(b, 0., -.034), at(b, BODY, -.004), at(a, BODY, -.004)], [top_of(name, start[2]["at"], .0005), top_of(name, p[2]["end"], .0005), top_of(name, p[2]["end"], BODY), top_of(name, start[2]["at"], BODY)], ahead)
            start = q
    for n, (where, wide, thick, turn) in enumerate(flat):
        # There was no room for it, so it lies on top of the others.
        if lv == 2: break
        c, r = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        spot = lambda u, w, v: at(where + u * c - w * r, BODY + .0012 + v, -.0120 + u * r + w * c)
        for v0, v1, heap, kind in ((0., .0010, boards, 0), (.0010, thick - .0008, papers, 1), (thick - .0008, thick, boards, 0)):
            inset = .0025 * kind
            for (ua, wa), (ub, wb) in (((inset, -inset), (wide - inset, -inset)), ((wide - inset, -inset), (wide - inset, -.235)), ((inset, -.235), (inset, -inset))):
                out = plane(ub * 0. + (wb - wa) * -1., 0., (ub - ua) * 1.) - plane(0., 0., 0.)
                long = math.hypot(ub - ua, wb - wa)
                heap.quad([spot(ua, wa, v0), spot(ub, wb, v0), spot(ub, wb, v1), spot(ua, wa, v1)], [(0., 1. - v0), (long, 1. - v0), (long, 1. - v1), (0., 1. - v1)], out if out.length > 1e-6 else ahead, n)
        boards.quad([spot(0., 0., thick), spot(wide, 0., thick), spot(wide, -.235, thick), spot(0., -.235, thick)], [(0., 0.), (wide, 0.), (wide, .235), (0., .235)], up, n)
    return here


def shelf_steel(y, z, lip=LIP, both=None, lv=0):
    """A shelf's section: the front folded down and back under itself. y: its front; both: where the rear folds the same way, else its back."""
    t = SHEET
    if lv == 0: front = [(y + .0100, z - lip + t), (y + .0100, z - lip), (y + .0014, z - lip), (y, z - lip + .0014), (y, z - .0018), (y + .0005, z - .0005), (y + .0018, z)]
    else: front = [(y + .0040, z - lip)] * (not both) + [(y, z - lip), (y, z - .0008), (y + .0008, z)]
    return front


def unit_steel(kit, lv, lods, name, double, tiers, form):
    """Posts that are one with the ends, shelves that hang in them, a cap, a kick plate, a back."""
    steel, black = worn("Prop_SteelPutty"), worn("Prop_SteelBlack")
    hw, y0, y1 = W / 2., -D / 2. * (2. if double else 1.), D / 2. * (2. if double else 1.)
    steps = (2, 1, 1)[lv]
    for sx in (-1., 1.):
        corner = [(hw - .0022 + .0022 * math.sin(a), y0 + .0022 - .0022 * math.cos(a)) for a in (math.pi / 2. * k / steps for k in range(steps + 1))]
        half = [(hw - POST, y0 + .0140), (hw - POST, y0 + .0006), (hw - POST + .0006, y0)] + corner
        rear = [(u, -v) for u, v in half[::-1]]
        # Between the two posts there is one thin sheet.
        line = half + rear + [(hw - .0016, y1 - .0140), (hw - .0016, y0 + .0140)] if lv < 2 else [(hw - POST, y0), (hw, y0), (hw, y1), (hw - POST, y1)]
        bar(kit, "closed end", steel, [[(sx * u, v, z) for u, v in line] for z in (0., H - CAP - .0008)], lods)
        if lv < 2:
            for front in ((True, False) if double else (True,)):
                plane = s.front(y0) if front else s.back(y1)
                slots = Body()
                x = sx * (hw - POST / 2.) * (1. if front else -1.)
                for k in range(40 if lv == 0 else 20):
                    z = .050 + k * .0508 * (1. if lv == 0 else 2.)
                    if z < H - .050: slots.mesh.faces.new([slots.mesh.verts.new(plane(x + u, z + v, .0002)) for u, v in ((-.0022, -.0070), (.0022, -.0070), (.0022, .0070), (-.0022, .0070))])
                slots.made(kit, "post slot", black, lods, wear=False)
    block(kit, "top cap", steel, s.top(H - CAP), (W, y1 - y0, CAP), (.0030, .0020, .0008)[lv], (.0024, .0016, .0008)[lv], lv, lods)
    under(kit, "cap underside", steel, H - CAP - .0010, (W, y1 - y0), (0., 0.), lods)       # below the ends' upper edge: no light comes in there
    xi = hw - POST
    faces = [(y0, 1.)] + ([(y1, -1.)] if double else [])
    for y, way in faces:
        bar(kit, "kick plate", steel, along([(y + way * .0100, .0015), (y + way * .0100, BASE - LIP - .0012), (y + way * .0124, BASE - LIP - .0012), (y + way * .0124, .0015)], -xi + .0006, xi - .0006), lods, wear=lv == 0)
    back = y1 - .0012 if not double else .0012
    bar(kit, "back panel", steel, along([(back - .0024, .002), (back, .002), (back, H - CAP), (back - .0024, H - CAP)], -xi - .0100, xi + .0100), lods, wear=False)
    for k, z in enumerate(tiers):
        front = shelf_steel(y0, z, both=double, lv=lv)
        if double: section = front + [(-u, v) for u, v in front[::-1]] + [(y1 - .0016, z - SHEET), (y0 + .0016, z - SHEET)] if lv == 0 else front + [(-u, v) for u, v in front[::-1]]
        else: section = front + [(y1 - .0040, z), (y1 - .0040, z - SHEET), (y0 + .0016, z - SHEET), (y0 + .0016, z - LIP + SHEET)] if lv == 0 else front + [(y1 - .0040, z), (y1 - .0040, z - SHEET), (y0 + .0040, z - SHEET)]
        bar(kit, "shelf", steel, along(section, -xi + .0008, xi - .0008), lods)


def open_shelf(kit, name, form="A", double=False, gappy=False, seed=0):
    register()
    use(kit)
    data = s.dress(kit, name)
    pitch = (H - BASE - CAP - .004) / 7.
    tiers = [BASE + k * pitch for k in range(7)]
    deep, xi = D - .024, W / 2. - POST
    faces = [s.front(-D / 2. * (2. if double else 1.) + .0060)] + ([s.back(D / 2. * 2. - .0060)] if double else [])
    dice = random.Random(f"{name} {form}")
    plan = {}
    for k in range(7):
        for side in range(len(faces)):
            holes, flat = (), ()
            if gappy and dice.random() < .75: holes = tuple((dice.uniform(.10 + .42 * j, .36 + .42 * j), dice.uniform(.035, .075)) for j in range(dice.choice((1, 1, 2))))
            if form == "B" and k in (2, 5): holes = ((.58 if k == 2 else .22, .060),)
            if form == "C" and k in (1, 4): holes = ((.80 if k == 1 else .40, .048),)
            if (form, k) in (("B", 3), ("C", 5), ("C", 3)) or gappy and dice.random() < .2: flat = ((dice.uniform(.08, .50), .298, dice.uniform(.007, .013), dice.uniform(-2.5, 2.5)),)
            plan[k, side] = holes, flat
    for lv in (0, 1, 2):
        lods = str(lv)
        unit_steel(kit, lv, lods, name, double, tiers, form)
        white = worn("Prop_PlasticWhite")
        tools = Paper(kit, "folders", "Prop_PaperAtlas", lods, None), Paper(kit, "boards", white, lods, FOLDER, 9), Paper(kit, "papers", white, lods, EDGES, 7)
        for k, z in enumerate(tiers):
            for side, plane in enumerate(faces):
                holes, flat = plan[k, side]
                here = shelf_of_folders(tools, lv, plane, -xi + .0015, xi - .0015, z + .0002, "AB"[(k + side + seed + (form == "C")) % 2], f"{form} {seed} {k} {side}", deep, holes, flat, 1 if double else 2)
                # A card on the shelf's edge says what begins there.
                u = -.270 + .090 * ((k * 5 + seed) % 7)
                edge = (s.front if side == 0 else s.back)(-D / 2. * (2. if double else 1.) * (1. if side == 0 else -1.))
                if lv == 1: paper(kit, "label card", edge, (u + .0006, z - .0126), (.0766, .0169), .4, white, lods, 1, CARD, own(f"{name} {form} {side}", k), 0., .0012)
                if lv == 0:
                    supports(kit, lods, plane, here, -xi + .0015, z, deep)
                    holder(kit, lods, 1, worn("Prop_SteelPutty"), edge, (u, z - .0126), (.0820, .0210), (.0760, .0165), .0006, .4, number=own(f"{name} {form} {side}", k))
        for heap in tools: heap.done()
    s.fits(kit, data)
    settle(kit)


def supports(kit, lods, plane, here, x0, z, deep):
    """Plates that stand between the folders and keep them upright, their upper front corner round."""
    steel = worn("Prop_SteelPutty")
    for share in (.24, .50, .77):
        near = min(here, key=lambda item: abs(item[0] - share * (here[-1][0] + here[-1][1])))
        x, lean = x0 + near[0] - .0004, near[3]
        line = [(-.0150, .0001), (-.0150, .1720), (-.0190, .1900), (-.0300, .2000), (-.0450, .2030), (-deep, .2030), (-deep, .0001)]
        mesh = [[plane(x + u + lean * v, z + v, w) for w, v in line] for u in (0., .0010)]
        bar(kit, "file support", steel, mesh, lods, wear=False)


# ---------------------------------------------------------------- shelves that roll
def mobile(kit, name, bays, cartons=False, seed=0):
    """A carriage on rails with a double row of bays. At the aisle it has an end of laminate in black edging, a handle with three arms that
    drives the wheels through a chain, two frames for cards, and a steel plate where feet strike."""
    import _struct_l0 as unity
    register()
    kitlib.register_slot("Prop_WoodLaminate", (.30, .19, .10), .5)
    use(kit)
    data = s.dress(kit, name)
    steel, dark, black, laminate, metal = worn("Prop_SteelPutty"), worn("Prop_SteelBlack"), worn("Prop_PlasticBlack"), "Prop_WoodLaminate", "Prop_Aluminium"
    bay, deep2, te, tl, base = .914, .610, .022, .034, .130
    long = bays * bay
    # Blender's x is Unity's the other way round: the aisle's end is at the left here.
    left = -(long + te + tl) / 2.
    xa, xb = left + tl, left + tl + long
    pitch = (H - base - CAP - .004) / 7.
    tiers = [base + k * pitch for k in range(7)]
    y0 = -deep2 / 2.
    faces = (s.front(y0 + .0060), s.back(-y0 - .0060))
    for lv in (0, 1, 2):
        lods = str(lv)
        # The carriage: two long channels and what they carry; the wheels run inside, only a shadow shows under it.
        for way in (1., -1.):
            y = y0 + .0200
            line = [(y + .0240, .0362), (y + .0012, .0362), (y, .0374), (y, .1038), (y + .0012, .1050), (y + .0240, .1050), (y + .0240, .1020), (y + .0030, .1020), (y + .0030, .0392), (y + .0240, .0392)] if lv < 2 else [(y + .020, .0362), (y, .0362), (y, .1050), (y + .020, .1050)]
            bar(kit, "carriage", steel, [[(x, way * v, z) for v, z in line] for x in (left + .0100, xb + te - .0100)], lods)
            kick = y0 + .0120
            bar(kit, "toe kick", steel, [[(x, way * v, z) for v, z in ((kick, .1070), (kick, base - LIP - .0006), (kick + .0024, base - LIP - .0006), (kick + .0024, .1070))] for x in (xa, xb)], lods, wear=False)
        bar(kit, "carriage deck", dark, along([(y0 + .0240, .0420), (y0 + .0240, .1060), (-y0 - .0240, .1060), (-y0 - .0240, .0420)], left + .0120, xb + te - .0120), lods, wear=False)
        bar(kit, "centre panel", steel, along([(-.0012, .1060), (-.0012, H - CAP), (.0012, H - CAP), (.0012, .1060)], xa, xb), lods, wear=False)
        # The cap ends at the aisle's panel; what one sees of it from below, and of the two ends from between the shelves, is steel.
        head = left + .0182
        block(kit, "top cap", steel, s.top(H - CAP, (head + xb + te) / 2., 0.), (xb + te - head, deep2, CAP), .0030, (.0024, .0016, .0008)[lv], lv, lods)
        under(kit, "cap underside", steel, H - CAP - .0010, (xb + te - head, deep2), ((head + xb + te) / 2., 0.), lods)
        for plane, foot in ((s.right(head), .0440), (s.left(xb), .1070)): Body().fill(rounded(deep2 - .0010, H - CAP - foot, .0010, 1, (0., (H - CAP + foot) / 2.)), [], plane).made(kit, "end lining", steel, lods, wear=False)
        block(kit, "plain end", steel, s.right(xb), (deep2, H - .1060 - CAP - .0008, te), .0030, (.0022, .0014, .0008)[lv], lv, lods, (0., (H - CAP + .1060) / 2.), 0.)
        # Posts between the bays, one on each face, with their slots.
        for b in range(bays + 1):
            x = xa + b * bay
            half = .0100 if 0 < b < bays else .0110
            mid = x + (.0110 if b == 0 else -.0110 if b == bays else 0.)
            for way in (1., -1.):
                line = [(half, y0 + .0300), (half, y0 + .0036), (half - .0008, y0 + .0030), (-half + .0008, y0 + .0030), (-half, y0 + .0036), (-half, y0 + .0300)] if lv < 2 else [(half, y0 + .0300), (half, y0 + .0030), (-half, y0 + .0030), (-half, y0 + .0300)]
                bar(kit, "upright", steel, [[(mid + u, way * v, z) for u, v in line] for z in (.1060, H - CAP)], lods, wear=lv == 0)
                if lv == 0:
                    plane, slots = (s.front if way > 0. else s.back)(way * (y0 + .0030)), Body()
                    for k in range(37):
                        z = .150 + k * .0508
                        slots.mesh.faces.new([slots.mesh.verts.new(plane(mid * way + u, z + v, .0002)) for u, v in ((-.0022, -.0070), (.0022, -.0070), (.0022, .0070), (-.0022, .0070))])
                    slots.made(kit, "post slot", dark, lods, wear=False)
        for k, z in enumerate(tiers):
            front = shelf_steel(y0, z, both=True, lv=lv)
            section = front + [(-u, v) for u, v in front[::-1]] + ([(-y0 - .0016, z - SHEET), (y0 + .0016, z - SHEET)] if lv == 0 else [])
            bar(kit, "shelf", steel, along(section, xa + .0006, xb - .0006), lods, wear=lv == 0)
        aisle(kit, lv, lods, left, deep2, laminate, metal, dark, black, name)
        white = worn("Prop_PlasticWhite")
        tools = Paper(kit, "folders", "Prop_PaperAtlas", lods, None), Paper(kit, "boards", white, lods, FOLDER, 9), Paper(kit, "papers", white, lods, EDGES, 7)
        for k, z in enumerate(tiers):
            for b in range(bays):
                for side, plane in enumerate(faces):
                    # Unity's bays count from the other end.
                    if cartons and k < 3 and (bays - 1 - b + side + k) % 2 == 0: continue
                    u0, u1 = xa + b * bay + (.0230 if b == 0 else .0115), xa + (b + 1) * bay - (.0230 if b == bays - 1 else .0115)
                    if side: u0, u1 = -u1, -u0
                    dice = random.Random(f"{name} {k} {b} {side}")
                    holes = ((dice.uniform(.15, .80), dice.uniform(.030, .060)),) if dice.random() < .18 else ()
                    shelf_of_folders(tools, min(lv * 2, 2), plane, u0, u1, z + .0002, "AB"[(k + b + side + seed) % 2], f"{name} {k} {b} {side}", deep2 / 2. - .0240, holes, (), 0)
        for heap in tools: heap.done()
        if cartons:
            before = list(kit.parts)
            meta = {key: list(v) if isinstance(v, list) else v for key, v in kit.meta.items()}
            unity.mobile_shelving(kit, lv, bays=bays, cartons=True)
            kit.meta = meta
            for part in [p for p in kit.parts if p not in before]:
                if part.name.split(".")[0] == "cartons": tell(part, lods, wear=False)
                else:
                    kit.parts.remove(part)
                    bpy.data.objects.remove(part)
    s.fits(kit, data, .0045)
    settle(kit)


def aisle(kit, lv, lods, left, deep2, laminate, metal, dark, black, name):
    """The end that faces the aisle."""
    low, high, plane = .0420, H - .0060, s.left(left + .0180)
    hw = deep2 / 2. - .0125
    panel = Body()
    layer = panel.mesh.loops.layers.uv.new("UVMap")
    face = panel.mesh.faces.new([panel.mesh.verts.new(plane(u, v, .0160)) for u, v in ((-hw, low), (hw, low), (hw, high), (-hw, high))])
    # The grain stands upright; in the picture it lies along U.
    for loop, (u, v) in zip(face.loops, ((-hw, low), (hw, low), (hw, high), (-hw, high))): loop[layer].uv = (v, u)
    tell(kit._new_object("end panel laminate", panel.mesh, laminate, "keep", "xz"), lods, wear=False)
    # Black vinyl edging round it, a little proud.
    line = lambda inset: rounded(2. * (hw + .0125) - 2. * inset, high - low + .0060 - 2. * inset, max(.0060 - inset, .0006), (3, 1, 1)[lv], (0., (low + high) / 2.))
    shape = ((.0130, .0161), (.0110, .0178), (.0030, .0178), (.0008, .0166), (0., .0146), (0., 0.)) if lv == 0 else ((.0130, .0161), (.0060, .0176), (0., .0150), (0., 0.))
    Body().rings([[plane(u, v, out) for u, v in line(i)] for i, out in shape]).made(kit, "end trim", black, lods)
    face_ = s.left(left + .0020)
    if lv < 2:
        block(kit, "kick plate", metal, face_, (2. * hw - .020, .1500, .0014), .0020, .0006, lv, lods, (0., low + .0900))
        for u in (-.120, .120): holder(kit, lods, lv, dark, face_, (u, 1.560), (.1360, .0860), (.1260, .0760), .0006, .3, number=own(f"{name} card", u > 0.), scale=.42)
    else:
        Body().fill(rounded(2. * hw - .020, .1500, .0020, 1, (0., low + .0900)), [], face_, .0014).made(kit, "kick plate", metal, lods, wear=False)
        for u in (-.120, .120): paper(kit, "label card", face_, (u, 1.560), (.1266, .0764), .3, worn("Prop_PlasticWhite"), lods, 1, CARD, own(f"{name} card", u > 0.), 0., .0014, .42)
    hub = (0., 1.050)
    n = (28, 14, 8)[lv]
    ring = lambda r, out: [face_(u, v, out) for u, v in s.circle(r, n, hub)]
    Body().rings([ring(.0300, .0300), ring(.0560, .0270), ring(.0680, .0200), ring(.0700, .0060), ring(.0700, 0.)][:: (1, 1, 2)[lv]]).made(kit, "wheel housing", dark, lods, TOUCHED if lv == 0 else None, wear=False)
    Body().rings([ring(.0120, .0620), ring(.0230, .0600), ring(.0280, .0520), ring(.0280, .0300), ring(.0300, .0290)][:: (1, 1, 2)[lv]]).fill(s.circle(.0120, n, hub), [], face_, .0620).made(kit, "wheel hub", black, lods, wear=False)
    for k in range(3):
        a = math.radians(90. + 120. * k + 11.)
        ux, uz = math.cos(a), math.sin(a)
        # An arm: broad at the hub, narrow in the middle, round where the hand takes it, bent a little away from the panel.
        stations = ((.0180, .0170, .0300, .0520), (.0500, .0120, .0330, .0520), (.0900, .0100, .0400, .0560), (.1300, .0115, .0460, .0620), (.1500, .0150, .0480, .0660), (.1620, .0120, .0490, .0650), (.1665, .0050, .0510, .0630)) if lv == 0 else ((.0180, .0160, .0300, .0520), (.0900, .0100, .0400, .0560), (.1500, .0140, .0480, .0650), (.1660, .0080, .0500, .0640))
        rings = []
        for d, half, w0, w1 in stations:
            c = (hub[0] + ux * d, hub[1] + uz * d)
            e = min(.0040, half * .5)
            rings.append([face_(c[0] - uz * p, c[1] + ux * p, w) for p, w in ((-half, w0 + e), (-half + e, w0), (half - e, w0), (half, w0 + e), (half, w1 - e), (half - e, w1), (-half + e, w1), (-half, w1 - e))])
        bar(kit, "wheel arm", black, rings, lods, TOUCHED, wear=False)
        if lv < 2:
            c, m = (hub[0] + ux * .1500, hub[1] + uz * .1500), (14, 7)[lv]
            grip = lambda r, out: [face_(u, v, out) for u, v in s.circle(r, m, c)]
            Body().rings([grip(.0060, .1180), grip(.0125, .1165), grip(.0150, .1100), grip(.0140, .0900), grip(.0120, .0740), grip(.0130, .0640)][:: (1, 2)[lv]]).fill(s.circle(.0060, m, c), [], face_, .1180).made(kit, "spinner knob", black, lods, TOUCHED, wear=False)


def build_MobileShelving_Rail(kit):
    """Three metres of rail: a ramp of aluminium with grooves for the foot, screwed down, and the steel head on which the wheels run."""
    register()
    use(kit)
    data = s.dress(kit, "Kit_MobileShelving_Rail")
    metal, steel = "Prop_Aluminium", "Prop_StainlessSatin"
    for lv in (0, 1, 2):
        lods = str(lv)
        half = [(.0500, 0.), (.0498, .0016), (.0440, .0054), (.0432, .0044), (.0424, .0062), (.0366, .0100), (.0358, .0090), (.0350, .0106), (.0292, .0146), (.0284, .0136), (.0276, .0152), (.0170, .0216), (.0155, .0222), (.0112, .0222), (.0112, .0200)] if lv == 0 else [(.0500, 0.), (.0160, .0221), (.0112, .0221), (.0112, .0200)]
        line = half + [(-u, v) for u, v in half[::-1]]
        ends = ((-1.500, .06), (-1.440, 1.), (1.440, 1.), (1.500, .06))
        bar(kit, "rail ramp strip", metal, [[(u * (1. if k > .5 else .9), y, max(0., v * k)) for u, v in line] for y, k in ends], lods, wear=False)
        head = [(.0100, .0190), (.0100, .0280), (.0094, .0294), (.0080, .0300), (-.0080, .0300), (-.0094, .0294), (-.0100, .0280), (-.0100, .0190)] if lv < 2 else [(.0100, .0190), (.0100, .0300), (-.0100, .0300), (-.0100, .0190)]
        bar(kit, "rail head", steel, [[(u, y, v) for u, v in head] for y in (-1.4380, 1.4380)], lods, wear=False)
        if lv == 0:
            for k in range(8):
                for sx in (-1., 1.):
                    y = -1.3300 + k * .3800
                    # Countersunk in the slope.
                    lean = Vector((sx * .0221, 0., .0340)).normalized()
                    o, x = Vector((sx * .0322, y, .0120)), Vector((0., 1., 0.))
                    z = lean.cross(x)
                    plane = lambda u, v, w=0.: o + x * u + z * v * (1. if sx > 0. else -1.) + lean * w
                    Body().fill(s.circle(.0044, 10), [], plane, .0006).made(kit, "rail screw", steel, lods, wear=False)
                    Body().fill([(-.0030, -.0005), (.0030, -.0005), (.0030, .0005), (-.0030, .0005)], [], plane, .0008).made(kit, "rail screw slot", worn("Prop_SteelBlack"), lods, wear=False)
    s.fits(kit, data)


def build_MobileShelving_3(kit): mobile(kit, "Kit_MobileShelving_3", 3)
def build_MobileShelving_4(kit): mobile(kit, "Kit_MobileShelving_4", 4)
def build_MobileShelving_5(kit): mobile(kit, "Kit_MobileShelving_5", 5)
def build_MobileShelving_5_Cartons(kit): mobile(kit, "Kit_MobileShelving_5_Cartons", 5, True)
def build_OpenShelfFile(kit): open_shelf(kit, "Kit_OpenShelfFile", "A")
def build_OpenShelfFile__B(kit): open_shelf(kit, "Kit_OpenShelfFile", "B", seed=3)
def build_OpenShelfFile__C(kit): open_shelf(kit, "Kit_OpenShelfFile", "C", seed=5)
def build_OpenShelfFile_Gappy(kit): open_shelf(kit, "Kit_OpenShelfFile_Gappy", "A", gappy=True, seed=1)
def build_OpenShelfFile_Double(kit): open_shelf(kit, "Kit_OpenShelfFile_Double", "A", double=True)
def build_OpenShelfFile_DoubleGappy(kit): open_shelf(kit, "Kit_OpenShelfFile_DoubleGappy", "A", double=True, gappy=True, seed=1)
