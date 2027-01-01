"""The steel file cabinets of the office, for the Unreal build only: lateral files and letter files of about 1985, the way they were folded.
The case is one sheet whose front edges turn in, the top is a cap of its own, each drawer has a pressed front with a trough for the fingers
and an aluminium pull across it, a holder with a card, and a gap all round through which one sees the dark.

Unity's sizes, collision and anchors stay (Tools/Blender/frontrooms_kit/assets/{filing_cabinet,_struct_l0}.py). Blender axes: -y is the
front, z up, the origin on the floor.
"""
import math
import random

from mathutils import Matrix, Vector

import kitlib
import unreal_shapes as s
import unreal_wear
from unreal_computers import paper
from unreal_lived import box, move
from unreal_shapes import Body, block, rounded, tell
from unreal_storage import along, bar, settle, under, upright
from unreal_wear import LABEL, NOTE, PAGE, TAG, TOUCHED, own, use, worn

MODELS = {"structures_lateral_file_4": ("Kit_LateralFile_4", "ABCD"), "structures_lateral_file_5": ("Kit_LateralFile_5", "ABC"), "structures_lateral_file_2": ("Kit_LateralFile_2", "ABC"),
          "structures_lateral_file_4_open": ("Kit_LateralFile_4_Open", "AB"), "filing_cabinet": ("Kit_FilingCabinet", "ABC")}
SMOOTH_ANGLE, REFINE = 30.0, False
CARD = getattr(unreal_wear, "CARD", LABEL)              # a white card with a line of writing
MEMO = (.170, .220)


def register():
    kitlib.register_slot("Trans_AluminiumSatin", (.55, .55, .54), .35)
    kitlib.register_slot("Prop_Aluminium", (.55, .55, .54), .35)
    kitlib.register_slot("Prop_StainlessSatin", (.45, .45, .44), .35)
    kitlib.register_slot("Prop_Chrome", (.60, .60, .60), .15)
    kitlib.register_slot("Prop_ChromeSatin", (.50, .50, .50), .35)
    kitlib.register_slot("Prop_Label", (.7, .68, .6), .6)
    kitlib.register_slot("Prop_PaperAtlas", (.6, .55, .4), .7)


def pressed(kit, name, slot, points, x0, x1, y, lods, lv, cheek=.011, crown=0., edge=.0020, kind=None, number=None):
    """A drawer's front pressed from one sheet. points: (out, z) of its section where the trough is open, then (out, z) at the cheeks that
    close it, and whether the sheet swells there; x0, x1: its sides; y: the plane of its face."""
    zs = [p[3] for p in points]
    mid, half, xm, hx = (min(zs) + max(zs)) / 2., (max(zs) - min(zs)) / 2., (x0 + x1) / 2., (x1 - x0) / 2.

    def ring(x, drop, open_):
        out = []
        for w0, z0, w1, z1, swells in points:
            w, z = w1 + (w0 - w1) * open_, z1 + (z0 - z1) * open_
            if swells: w += crown * max(0., 1. - ((x - xm) / hx) ** 2)
            if w > -edge - .0005: w -= drop
            out.append((x, y - w, mid + (z - mid) * (1. - drop / half)))
        return out

    steps = (2, 1, 1)[lv]
    near = [(edge * (1. - math.cos(a)), edge * (1. - math.sin(a)), 0.) for a in (math.pi / 2. * k / steps for k in range(steps + 1))]
    if cheek and lv < 2: near += [(cheek, 0., 0.), (cheek + .0012, 0., 1.)]
    inner = [xm - hx * .45, xm, xm + hx * .45] if crown and lv == 0 else []
    last = near[-1][2]
    rings = [ring(x0 + d, drop, o) for d, drop, o in near] + [ring(x, 0., last) for x in inner] + [ring(x1 - d, drop, o) for d, drop, o in near[::-1]]
    rims = tuple((k, [len(points) - 1], None, None) for k in range(len(rings) - 1))       # its back, which nobody sees
    if cheek and lv < 2:
        # Beside the trough the face is too narrow for a frame on both sides: the strip from the edge to the trough is the worn edge itself.
        flat = [i for i in range(len(points) - 1) if not points[i][2] and not points[i + 1][2]]
        below, last = [i for i in flat if not points[i][0] and not points[i + 1][0]], len(rings) - 2 - steps
        rims += ((steps, flat, 0., 1.), (steps + 1, below, None, None), (last - 1, below, None, None), (last, flat, 1., 0.))
    return bar(kit, name, slot, rings, lods, kind, number=number, rims=rims)


def trough(z0, z1, lv, lip=.0095, high=.025, deep=.0150, back=.018):
    """The section of such a front from its lower edge to the trough under the pull."""
    zt = z1 - lip - high
    if lv == 2: return [(-back, z0, -back, z0, False), (0., z0, 0., z0, False), (0., zt, 0., zt, False), (-back, zt, -back, zt, False)]
    flat = lambda w, z, swells=False: (w, z, w, z, swells)
    top = z1 - lip - .0004
    if lv == 1: return [flat(-back, z0), flat(-.0012, z0), flat(0., z0 + .0012), (0., zt, 0., zt, False), (-deep, zt + .001, 0., zt + .004, False), (-deep, top, 0., top, False), flat(-back, top)]
    high_ = zt - z0
    # The row just above the lower edge keeps the shade of its round from running up the whole side.
    return [flat(-back, z0 + .0006), flat(-.0020, z0), flat(-.0006, z0 + .0006), flat(0., z0 + .0020), flat(0., z0 + .0120), flat(0., z0 + .30 * high_, True), flat(0., z0 + .62 * high_, True),
            (0., zt - .0020, 0., zt - .0020, False), (-.0006, zt - .0006, 0., zt - .0006, False), (-.0022, zt, 0., zt, False), (-deep + .0020, zt + .0010, 0., zt + .0020, False),
            (-deep, zt + .0030, 0., zt + .0060, False), (-deep, top, 0., top - .0006, False), flat(-back, top)]


def pull(kit, slot, x0, x1, z, y, lods, lv, lip=.0095, back=.018):
    """The extruded aluminium pull across the top of a front, its lower edge curled in for the fingers."""
    line = [(-back, z - .0010), (-.0016, z - .0004), (.0002, z - .0014), (.0011, z - .0040), (.0008, z - .0072), (-.0008, z - lip + .0002), (-.0030, z - lip + .0004), (-.0036, z - lip + .0018), (-.0018, z - lip + .0030), (-.0016, z - .0040), (-back, z - .0040)]
    if lv: line = [(-back, z - .0004), (.0008, z - .0010), (.0008, z - lip), (-.0030, z - lip), (-back, z - .0040)] if lv == 1 else [(-back, z), (.0006, z), (.0006, z - lip), (-back, z - lip)]
    section = [(y - w, h) for w, h in line]
    return bar(kit, "pull", slot, along(section, x0, x1), lods, TOUCHED)


def holder(kit, lods, lv, slot, plane, at, size, window, card, turn=0., kind=CARD, number=.5, scale=1.):
    """A stamped holder and the card that somebody slid into it. card: None when it fell out."""
    if lv == 2: return
    n = (2, 1)[lv]
    ring = lambda w, h, r, out: [plane(u, v, out) for u, v in rounded(w, h, r, n, at)]
    (w, h), (a, b) = size, window
    rows = [ring(w, h, .0020, 0.), ring(w, h, .0020, .0014), ring(w - .0010, h - .0010, .0018, .0021), ring(a + .0012, b + .0012, .0014, .0021), ring(a, b, .0010, .0015), ring(a, b, .0010, .0002)]
    if lv: rows = [ring(w, h, .0020, 0.), ring(w, h, .0020, .0019), ring(a, b, .0010, .0019), ring(a, b, .0010, .0002)]
    Body().rings(rows[::-1]).made(kit, "label holder", slot, lods, wear=False)
    if card is None: return
    if callable(card): card()
    else: paper(kit, "label card", plane, (at[0] + card, at[1]), (a + .0006, b + .0004), turn, worn("Prop_PlasticWhite"), lods, 1, kind, number, 0., .0007, scale)


def lock(kit, lods, lv, plane, at, radius=.0098, proud=.0058, slot="Prop_Chrome"):
    """A pin lock: its collar, its barrel, the slot for the key."""
    if lv == 2: return
    n = (20, 10)[lv]
    ring = lambda r, out: [plane(u, v, out) for u, v in s.circle(r, n, at)]
    if lv == 0:
        Body().rings([ring(radius * .60, proud), ring(radius * .68, proud + .0002), ring(radius * .74, proud - .0010), ring(radius * .86, proud - .0008), ring(radius * .97, proud - .0024), ring(radius, 0.)]).fill(s.circle(radius * .60, n, at), [], plane, proud).made(kit, "lock", slot, lods, TOUCHED, wear=False)
        Body().fill(rounded(.0013, .0068, .0005, 1, at), [], plane, proud + .0002).made(kit, "keyway", worn("Prop_SteelBlack"), lods, wear=False)
    else: Body().rings([ring(radius * .9, proud - .0005), ring(radius, 0.)]).fill(s.circle(radius * .9, n, at), [], plane, proud - .0005).made(kit, "lock", slot, lods, wear=False)


def magnet(kit, lods, plane, at, radius=.0120, high=.0062):
    rings = [[plane(u, v, w) for u, v in s.circle(r, 14, at)] for r, w in ((radius * .55, high * .92), (radius * .70, high), (radius * .92, high * .86), (radius, high * .60), (radius, 0.))]
    Body().rings(rings).fill(s.circle(radius * .55, 14, at), [], plane, high * .92).made(kit, "magnet", worn("Prop_SteelBlack"), lods, wear=False)


class Stuck:
    """Paper on steel: a memo under one magnet, notes, a strip of tape with writing. The same at every level, flat from afar."""

    def __init__(self, kit, levels, name):
        self.kit, self.levels, self.name, self.count = kit, levels, name, 0

    def sheet(self, plane, at, size, turn, kind, curl, out=.0004, scale=1., name="note"):
        self.count += 1
        for lods, lv in self.levels: paper(self.kit, name, plane, at, size, turn, worn("Prop_PlasticWhite"), lods, lv, kind, own(self.name, self.count), curl if lv == 0 else 0., out, scale)

    def memo(self, plane, x, z, turn, curl):
        self.sheet(plane, (x, z), MEMO, turn, PAGE, curl, scale=1.27, name="memo")
        c, t = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        u, v = .07 * MEMO[0], MEMO[1] / 2. - .024
        magnet(self.kit, "01", plane, (x + u * c - v * t, z + u * t + v * c))

    def note(self, plane, x, z, turn, curl=.011): self.sheet(plane, (x, z), (.0762, .0762), turn, NOTE, curl, scale=.6)
    def tag(self, plane, x, z, turn): self.sheet(plane, (x, z), (.0340, .0130), turn, TAG, 0., name="asset tag")
    def tape(self, plane, x, z, turn): self.sheet(plane, (x, z), (.0720, .0190), turn, CARD, 0., name="tape")


def hang(parts, out, roll):
    """A drawer that was pushed shut with a hip: out metres of it still show, and it hangs roll degrees askew."""
    ends = [box(p) for p in parts]
    lo, hi = [Vector([f(e[k][i] for e in ends) for i in range(3)]) for k, f in ((0, min), (1, max))]
    mid = (lo + hi) / 2.
    by = Matrix.Translation((0., -out, 0.)) @ Matrix.Translation(mid) @ Matrix.Rotation(math.radians(roll), 4, "Y") @ Matrix.Translation(-mid)
    for part in parts: move(part, by)


# ---------------------------------------------------------------- lateral files
W, D, HIGH = .914, .457, {2: .724, 4: 1.334, 5: 1.670}
PLINTH, CAP, STILE, GAP = .064, .022, .0155, .0030
FRONT = -(D / 2. - .004)                                # the plane of the drawers


def sheet_side(x, hw, front, back, lv, fold=.0165, r=.0025):
    """Seen from above, one side of a case: the front edge folds in round a small bend, and the back is lapped over in a seam."""
    steps = (3, 1, 1)[lv]
    line = [(hw - fold, front + .018), (hw - fold, front + .0006), (hw - fold + .0006, front)]
    line += [(hw - r + r * math.sin(a), front + r - r * math.cos(a)) for a in (math.pi / 2. * k / steps for k in range(steps + 1))]
    if lv == 0: line += [(hw, back - .0180), (hw - .0009, back - .0176), (hw - .0009, back - .0166), (hw, back - .0162)]
    line += [(hw, back - .0010), (hw - .0010, back), (hw - fold, back)]
    return [(x * u, v) for u, v in line]


def lateral(kit, name, drawers, form="A", opened=None):
    register()
    use(kit)
    data = s.dress(kit, name)
    steel, black, satin = worn("Prop_SteelPutty"), worn("Prop_SteelBlack"), "Trans_AluminiumSatin"
    H = HIGH[drawers]
    body, hw = H - CAP - PLINTH, W / 2.
    dh, rows = body / drawers, [[] for _ in range(drawers)]
    lost = {"B": 0, "C": 1}.get(form)
    levels = [0, 1, 2]
    for lv in levels:
        lods = str(lv)
        low, top = PLINTH, H - CAP - .0016
        for x in (-1., 1.): bar(kit, "case side", steel, upright(sheet_side(x, hw, FRONT + .0016, D / 2. - .0006, lv), low, top), lods)
        bar(kit, "case back", steel, along([(D / 2. - .0012, low), (D / 2. - .0012, top), (D / 2. - .0040, top), (D / 2. - .0040, low)], -hw + .0160, hw - .0160), lods, wear=False)
        # Under the cap and behind the gaps it is dark.
        bar(kit, "gap liner", black, along([(FRONT + .0205, low + .001), (FRONT + .0205, H - CAP + .0004), (D / 2. - .0060, H - CAP + .0004), (D / 2. - .0060, low + .001)], -hw + .0060, hw - .0060), lods, wear=False)
        bar(kit, "case floor", steel, along([(FRONT + .0016, low), (FRONT + .0016, low + .0012), (D / 2. - .0040, low + .0012), (D / 2. - .0040, low)], -hw + .0160, hw - .0160), lods, wear=False)
        block(kit, "top", steel, s.top(H - CAP, 0., -.0020), (W + .0036, D + .0036, CAP), (.0040, .0030, .0010)[lv], (.0030, .0022, .0010)[lv], lv, lods)
        under(kit, "top underside", steel, H - CAP, (W + .0036, D + .0036), (0., -.0020), lods)
        # The plinth stands back, and the sheet of its front has a seam at each end.
        px, pf, pb = hw - .030, FRONT + .0330, D / 2. - .0350
        block(kit, "plinth", steel, s.top(0., 0., (pf + pb) / 2.), (2. * px, pb - pf, PLINTH + .0006), .0020, .0006, min(lv + 1, 2), lods)
        if lv == 0:
            for x in (-1., 1.): Body().fill(rounded(.0009, PLINTH - .004, .0004, 1, (x * (px - .020), PLINTH / 2.)), [], s.front(pf), .0002).made(kit, "plinth seam", black, lods, wear=False)
        for k in range(drawers):
            z0, z1, before = PLINTH + k * dh + GAP / 2., PLINTH + (k + 1) * dh - GAP / 2. - (.0016 if k == drawers - 1 else 0.), len(kit.parts)
            x1 = hw - STILE - .0010 - GAP
            y = FRONT - (.38 if k == opened else 0.)
            pressed(kit, "drawer front", steel, trough(z0, z1, lv), -x1, x1, y, lods, lv, crown=.0008, number=own(name + form, k))
            pull(kit, satin, -x1 + .0006, x1 - .0006, z1, y, lods, lv)
            zt = z1 - .0345
            dark = [(y + .0146, zt + .0012), (y + .0146, z1 - .0070), (y + .0170, z1 - .0070), (y + .0170, zt + .0012)] if lv < 2 else [(y + .0020, zt - .001), (y + .0020, z1 - .0070), (y + .0100, z1 - .0070), (y + .0100, zt - .001)]
            bar(kit, "finger recess", black, along(dark, -x1 + .0120, x1 - .0120), lods, wear=False)
            plane = s.front(y)
            holder(kit, lods, lv, "Prop_Chrome", plane, (0., z1 - .068), (.0820, .0340), (.0710, .0250), None if k == lost else (.0004, -.0006, .0008, 0., -.0003)[k], (.5, -.4, .3, 0., -.6)[k], number=own(name + form + "card", k))
            if k == drawers - 1: lock(kit, lods, lv, plane, (x1 - .070, zt - .0300))
            rows[k] += kit.parts[before:]
        if opened is not None: drawer_box(kit, lv, lods, FRONT - .38, PLINTH + opened * dh, dh, steel, satin)
    s.fits(kit, data)
    stuck, front = Stuck(kit, [("0", 0), ("12", 2)], name + form), s.front(FRONT - .0009)
    mids = [PLINTH + (k + .5) * dh - .012 for k in range(drawers)]
    last = drawers - 1
    # Nothing hangs on the drawer that stands out, where the sheet would be inside it.
    if form == "B" and opened is None:
        stuck.memo(front, -.265, mids[last - 1 if drawers > 2 else last], -1.8, .012)
        hang(rows[0], .0040, .10)
    if form == "B" and opened is not None:
        stuck.memo(front, .270, mids[0], 1.5, .012)
        hang(rows[last], .0030, .08)
    if form == "C":
        stuck.memo(front, .232, mids[last] - .004, 2.4, .015)      # clear of the lock
        if drawers > 2: stuck.note(front, -.120, mids[last - 1] + .050, 4., .012)
        hang(rows[1 if drawers > 2 else 0], .0044, -.09)
    if form == "D":
        # Magnets that hold nothing any more, and a name on a strip of tape.
        for at in ((-.330, mids[last] + .062), (-.296, mids[last] + .071), (.318, mids[last] + .010)): magnet(kit, "01", front, at, .0105)
        stuck.tape(front, -.215, mids[1] + .060, -1.1)
        stuck.tag(front, .330, mids[0] + .070, .8)
        hang(rows[2], .0036, .07)
    settle(kit)


def drawer_box(kit, lv, lods, y, z0, dh, steel, satin):
    """A drawer that was left open: its box, the slides, and two rows of hanging folders with what is in them."""
    import _struct_l0 as unity
    hw, deep = W / 2. - .016 - .008, .400
    zb, hb = z0 + .012, dh - .046
    y0, y1 = y + .020, y + .020 + deep
    for x in (-1., 1.):
        # A sheet with a rolled upper edge.
        line = [(hw - .0012, zb), (hw, zb), (hw, zb + hb - .0010), (hw - .0010, zb + hb), (hw - .0050, zb + hb), (hw - .0050, zb + hb - .0060), (hw - .0042, zb + hb - .0060), (hw - .0042, zb + hb - .0012), (hw - .0012, zb + hb - .0012)]
        if lv: line = [(hw - .0030, zb), (hw, zb), (hw, zb + hb), (hw - .0030, zb + hb)]
        bar(kit, "drawer side", steel, [[(x * u, v, w) for u, w in line] for v in (y0, y1)], lods, wear=lv == 0)
        if lv < 2:
            # The slides: a channel screwed to the drawer, and over its rear half the longer one that runs in it, a groove along its middle.
            a, b, c, d = zb + hb * .480, zb + hb * .600, zb + hb * .455, zb + hb * .625
            inner = [(0., a), (.0054, a), (.0054, a + .0060), (.0042, a + .0060), (.0042, a + .0012), (.0012, a + .0012), (.0012, b - .0012), (.0042, b - .0012), (.0042, b - .0060), (.0054, b - .0060), (.0054, b), (0., b)] if lv == 0 else [(0., a), (.0054, a), (.0054, b), (0., b)]
            outer = [(.0002, c), (.0058, c), (.0070, c + .0012), (.0070, c + .0110), (.0050, c + .0130), (.0050, d - .0130), (.0070, d - .0110), (.0070, d - .0012), (.0058, d), (.0002, d)] if lv == 0 else [(.0002, c), (.0070, c), (.0070, d), (.0002, d)]
            for section, ys in ((inner, (y0 + .006, y1 + .060)), (outer, (y0 + .120, y1 + .070))):
                bar(kit, "suspension", "Prop_ChromeSatin", [[(x * (hw + u), v, w) for u, w in section] for v in ys], lods, wear=False)
    bar(kit, "drawer bottom", steel, along([(y0, zb + .0006), (y0, zb + .0018), (y1 - .0008, zb + .0018), (y1 - .0008, zb + .0006)], -hw + .0006, hw - .0006), lods, wear=False)
    bar(kit, "drawer back", steel, along([(y1 - .0016, zb + .0003), (y1 - .0016, zb + hb - .004), (y1 - .0004, zb + hb - .004), (y1 - .0004, zb + .0003)], -hw + .0003, hw - .0003), lods, wear=lv == 0)
    rail = zb + hb - .0100
    for x in (-(hw - .0100), -.0080, .0080, hw - .0100):
        bar(kit, "file rail", satin, [[(x + u, v, rail + w) for u, w in ((-.0012, -.0140), (.0012, -.0140), (.0012, 0.), (-.0012, 0.))] for v in (y0 + .002, y1 - .002)], lods, wear=False)
    folders(kit, lv, lods, y0 + .012, y1 - .014, ((-(hw - .0120), -.0100), (.0100, hw - .0120)), rail, unity)


def folders(kit, lv, lods, y0, y1, rows, rail, unity):
    """Hanging folders: two green leaves on a steel rod, papers between them that bulge, a clear tab on every other one."""
    u0, v0, u1, v1 = unity.colour("hang_green")
    green = Body()
    uv = green.mesh.loops.layers.uv.new("UVMap")
    white = worn("Prop_PlasticWhite")

    def leaf(points, at=((u0, v0), (u1, v0), (u1, v1), (u0, v1))):
        for way in (1, -1):
            face = green.mesh.faces.new([green.mesh.verts.new(p) for p in points[::way]])
            for loop, t in zip(face.loops, at[::way]): loop[uv].uv = t

    for r, (a, b) in enumerate(rows):
        dice = random.Random(f"row {r}")
        n = (22, 22, 6)[lv]                             # as many at the second level, so that the dice deal the same ones
        step, y = (y1 - y0) / n, y0
        for k in range(n):
            full = .25 + .70 * dice.random()
            mid, half = y + step * (.5 + .12 * (dice.random() - .5)), step * .44 * full
            sag, high = .0015 * dice.random(), rail + .0016 - .0012 * dice.random()
            for side in (-1., 1.):
                # Each leaf hangs from its rod and leans away from its neighbour as far as the papers push it.
                leaf([(a + .003, mid + side * half, high - .0900), (b - .003, mid + side * half, high - .0900), (b - .003, mid + side * half * .55, high - sag), (a + .003, mid + side * half * .55, high - sag)])
            if lv == 0:
                # The paper is folded over the rod; of the steel only the hooks show, and they ride on the rails.
                for side in (-1., 1.):
                    at = mid + side * half * .55
                    leaf([(a + .003, at - .0012, high + .0004), (b - .003, at - .0012, high - sag + .0004), (b - .003, at + .0012, high - sag + .0004), (a + .003, at + .0012, high + .0004)])
                    for x0, x1 in ((a - .0030, a + .0060), (b - .0060, b + .0030)): bar(kit, "folder hook", "Prop_ChromeSatin", [[(x, at + u, high + w) for u, w in ((-.0009, -.0010), (.0009, -.0010), (0., .0009))] for x in (x0, x1)], lods, wear=False)
            if full > .42 and lv < 2:
                tops = Body()
                line = tops.mesh.loops.layers.uv.new("UVMap")
                left, right, down = a + .010 + .012 * dice.random(), b - .012 - .060 * dice.random(), .006 + .016 * dice.random()
                z = high - down
                near, far = mid - half * .48, mid + half * .48
                for pts, t in (([(left, near, z), (right, near, z + .0010), (right, far, z + .0010), (left, far, z)], [(0., near - mid), (right - left, near - mid), (right - left, far - mid), (0., far - mid)]),
                               ([(left, near, z - .050), (right, near, z - .050), (right, near, z + .0010), (left, near, z)], [(0., 0.), (right - left, 0.), (right - left, .0008), (0., .0008)])):
                    face = tops.mesh.faces.new([tops.mesh.verts.new(p) for p in pts])
                    for loop, (p, q) in zip(face.loops, t): loop[line].uv = (p, 1. - q - .02)
                tell(kit._new_object("papers", tops.mesh, white, "keep", "xz"), lods, unreal_wear.EDGES, own(f"papers {r}", k))
                for n in range(0 if k % 7 == 5 else 1 + (k * 5 % 3 == 1 and full > .6)):
                    # Manila folders stand a little higher than what holds them, each with its cut tab at one of three places.
                    tab, t0 = a + .012 + (b - a - .112) * ((k + n * 2) % 3) / 2., high + .0035 + .0070 * dice.random()
                    at, numbers = s.front(mid - half * (.40 - .55 * n)), own(f"manila {r} {n}", k)
                    for plane in (at, s.back(mid - half * (.40 - .55 * n) + .0006)):
                        way = 1. if plane is at else -1.
                        paper(kit, "manila", plane, (way * (a + b) / 2., t0 - .030), (b - a - .012, .060), 0., white, lods, 1, unreal_wear.FOLDER, numbers, 0.)
                        paper(kit, "manila tab", plane, (way * (tab + .0425), t0 + .0055), (.085, .0115), 0., white, lods, 1, unreal_wear.FOLDER, numbers, 0.)
            if lv < 2 and k % 2 == 0:
                x = a + .034 + (b - a - .120) * (k // 2 % 5) / 4.
                c0, d0, c1, d1 = unity.rect("HANG_TABS")
                p = c0 + (c1 - c0) * (.02 + .245 * (k // 2 % 4))
                q, back = p + (c1 - c0) * .22, mid - half * .55 - .0010
                leaf([(x, back, high - .002), (x + .052, back, high - .002), (x + .052, back + .0040, high + .0215), (x, back + .0040, high + .0215)], ((p, d0), (q, d0), (q, d1), (p, d1)))
            y += step
    tell(kit._new_object("hanging folders", green.mesh, "Prop_PaperAtlas", "keep", "xz"), lods, wear=False)


# ---------------------------------------------------------------- the letter file
def letter_file(kit, form="A"):
    import _storage_labels as labels
    register()
    use(kit)
    name = "Kit_FilingCabinet"
    data = s.dress(kit, name)
    steel, black, metal = worn("Prop_SteelPutty"), worn("Prop_SteelBlack"), "Prop_Aluminium"
    hw, top, kick, front, back = .1850, 1.3000, .0750, -.3220, .3260
    open0, open1, face = .0850, 1.2580, -.3250
    dh = (open1 - open0 - .0030 * 5.) / 4.
    rows, lost = [[] for _ in range(4)], {"B": 0, "C": 1}.get(form)
    for lv in (0, 1):
        lods = str(lv)
        for x in (-1., 1.):
            bar(kit, "case side", steel, upright(sheet_side(x, hw, front, back, lv, .0125, .0030), kick, top - .0012), lods)
            bar(kit, "case foot", steel, upright([(x * u, v) for u, v in ((hw - .0125, front + .050), (hw, front + .050), (hw, back), (hw - .0125, back))], .0060, kick), lods)
        rail = lambda z0, z1, n: bar(kit, n, steel, along([(front + .0002, z0), (front + .0002, z1), (front + .016, z1), (front + .016, z0)], -hw + .0125, hw - .0125), lods)
        rail(open1, top - .0012, "top rail")
        rail(kick, open0, "bottom rail")
        bar(kit, "toe kick", steel, along([(front + .050, .006), (front + .050, kick), (front + .053, kick), (front + .053, .006)], -hw + .0125, hw - .0125), lods, wear=False)
        bar(kit, "case underside", black, along([(front + .004, kick - .0004), (front + .004, kick), (back - .004, kick), (back - .004, kick - .0004)], -hw + .004, hw - .004), lods, wear=False)
        bar(kit, "gap liner", black, along([(face + .0230, open0 - .002), (face + .0230, top + .0004), (back - .006, top + .0004), (back - .006, open0 - .002)], -hw + .0060, hw - .0060), lods, wear=False)
        bar(kit, "case back", steel, along([(back - .0008, .0060), (back - .0008, top - .0012), (back - .0040, top - .0012), (back - .0040, .0060)], -hw + .0120, hw - .0120), lods, wear=False)
        block(kit, "back pan", steel, s.back(back - .0008), (.3060, 1.1200, .0034), .0120, .0026, lv, lods, (0., .6600))
        block(kit, "lid", steel, s.top(top), (.3800, .6600, .0200), (.0060, .0040)[lv], (.0050, .0036)[lv], lv, lods)
        under(kit, "lid underside", steel, top, (.3800, .6600), (0., 0.), lods)
        for x in (-.158, .158):
            for y in (-.262, .298): bar(kit, "glide", black, [[(x + u, y + v, z) for u, v in s.circle(.0130, (10, 6)[lv])] for z in (0., .0066)], lods, wear=False)
        for k in range(4):
            z0 = open0 + .0030 + k * (dh + .0030)
            z1, before, x1 = z0 + dh, len(kit.parts), hw - .0125 - .0028
            pressed(kit, "drawer face", steel, trough(z0, z1, lv, .0200, .0250, .0170, .0200), -x1, x1, face, lods, lv, .0085, .0007, number=own(name + form, k))
            wide_pull(kit, metal, x1 - .0006, z1, face, lods, lv)
            bar(kit, "finger recess", black, along([(face + .0166, z1 - .0440), (face + .0166, z1 - .0100), (face + .0195, z1 - .0100), (face + .0195, z1 - .0440)], -x1 + .0095, x1 - .0095), lods, wear=False)
            plane, hz = s.front(face), z1 - .0760
            card = None
            if k != lost:
                card = lambda: tell(labels.card(kit, 3 - k, .0780, .0250, (.0004, face - .0009, hz + .0006), name="file label card"), lods, wear=False)
            holder(kit, lods, lv, metal, plane, (0., hz), (.0880, .0340), (.0770, .0240), card)
            rows[k] += kit.parts[before:]
        rail_z = (open1 + top) / 2.
        lock(kit, lods, lv, s.front(front + .0002), (.1280, rail_z), .0110, .0052, metal)
        if lv == 0:
            badge = s.front(front + .0002)
            Body().rings([[badge(u, v, w) for u, v in rounded(.0440 - d, .0090 - d, .0012, 2, (-.1250, rail_z))] for d, w in ((.0008, .0008), (0., .0005), (0., 0.))]).fill(rounded(.0432, .0082, .0012, 2, (-.1250, rail_z)), [], badge, .0008).made(kit, "maker badge", metal, lods, wear=False)
        tell(labels.card(kit, 14, .064, .032, (.060, back + .0030, 1.120), facing="+y", name="asset tag"), lods, wear=False)
    s.fits(kit, data)
    stuck = Stuck(kit, [("0", 0), ("1", 2)], name + form)
    right, left, ahead = s.right(hw), s.left(-hw), s.front(face - .0008)
    mids = [open0 + .0030 + k * (dh + .0030) + dh / 2. for k in range(4)]
    if form == "B":
        stuck.memo(right, -.030, 1.020, 1.6, .013)
        stuck.note(ahead, .105, mids[2] - .020, -3., .010)
        hang(rows[1], .0035, .20)
    if form == "C":
        stuck.memo(left, .060, .985, -2.2, .016)
        stuck.tape(ahead, -.085, mids[0] + .020, 1.4)
        hang(rows[3], .0040, -.17)
        hang(rows[2], .0022, .10)
    settle(kit)


def wide_pull(kit, slot, x1, z, y, lods, lv):
    """The broad pull of a letter file: satin aluminium that bows out a little, a step along its upper edge, a hook below."""
    line = [(-.0200, z - .0010), (-.0016, z - .0004), (-.0002, z - .0012), (.0000, z - .0034), (-.0010, z - .0040), (-.0010, z - .0048), (.0004, z - .0056), (.0013, z - .0100), (.0010, z - .0150), (-.0004, z - .0188), (-.0024, z - .0200), (-.0042, z - .0192), (-.0040, z - .0178), (-.0014, z - .0168), (-.0012, z - .0070), (-.0200, z - .0060)]
    if lv: line = [(-.0200, z - .0004), (-.0002, z - .0008), (.0010, z - .0100), (-.0004, z - .0195), (-.0040, z - .0195), (-.0040, z - .0060), (-.0200, z - .0060)]
    bar(kit, "pull", slot, along([(y - w, h) for w, h in line], -x1, x1), lods, TOUCHED)


for _name, _build in {"LateralFile_4": lambda kit, form: lateral(kit, "Kit_LateralFile_4", 4, form), "LateralFile_5": lambda kit, form: lateral(kit, "Kit_LateralFile_5", 5, form), "LateralFile_2": lambda kit, form: lateral(kit, "Kit_LateralFile_2", 2, form),
                      "LateralFile_4_Open": lambda kit, form: lateral(kit, "Kit_LateralFile_4_Open", 4, form, 2), "FilingCabinet": letter_file}.items():
    for _form in "ABCD": globals()[f"build_{_name}" + ("" if _form == "A" else "__" + _form)] = lambda kit, build=_build, form=_form: build(kit, form)
