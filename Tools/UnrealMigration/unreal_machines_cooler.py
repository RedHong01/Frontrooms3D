"""The bottled water cooler for the Unreal build only, built like the American office coolers of about 1985 to 1996: a wrapper of steel round
the sides and the back, a moulded front with a tall niche and a panel on two screws below it, two taps with paddles, a tray with a grille
that lifts out, a moulded top with a ring and a gasket, and a five-gallon bottle upside down in it; behind, the wires of the condenser.

Size, collision and the anchors at the taps and on the bottle stay Unity's (assets/water_cooler.py). Three forms: A and B are white, C is
the oldest, almond with a print of walnut on its panel; the water stands at another height in each, other cups are left, A and C carry the
water company's label on the bottle, B a note.
"""
import math
import random

import bmesh
from mathutils import Vector

import kitlib
import unreal_shapes as s
from unreal_computers import paper
from unreal_machines import Print, louvres, moulding, screw, stands
from unreal_machines_copier_prints import at
from unreal_machines_parts import box, panel, shape
from unreal_shapes import Body, block, circle, hole, opening, rounded, tell
from unreal_wear import NOTE, TAG, TOUCHED, VENT, own, use, worn

MODELS = {"water_cooler": ("Kit_WaterCooler", "ABC")}
SMOOTH_ANGLE, REFINE = 36., False
ART = "Prop_CopierPanel"
kitlib.register_slot(ART, (.5, .5, .46), .5)
kitlib.register_slot("Prop_PlasticBlue", (.06, .16, .45), .5)
kitlib.register_slot("Prop_SlideLensRed", (.30, .03, .02), .3)
kitlib.register_slot("Prop_SlideLensGreen", (.03, .20, .06), .3)
W = .316                                                    # the wrapper; the moulded front and the top stand out a little
FRONT, FACE = -.146, -.160                                  # the front edge of the wrapper, the face of the moulding
LOW, SPLIT, HIGH = .030, .5540, .914                        # the lower panel, the joint, the moulded front above it
NICHE = (.214, .268, .7560)                                 # width, height, middle
DEEP = .0860
TOP = .9660
BOTTLE = .8660                                              # where the bottle's own zero lies, as in Unity
WATER = {"A": .392, "B": .214, "C": .330}                   # how high the water stands in the bottle


def colours(form):
    """Moulding, steel, lower panel. Most were white all over; the oldest here is almond, with a panel clad in a print of walnut."""
    white = worn("Prop_PlasticWhite")
    return (worn("Prop_PlasticBeige"), worn("Prop_SteelAlmond"), worn("Prop_WoodWalnut")) if form == "C" else (white, white, white)


def profile(form):
    """The bottle standing on its neck: (radius, height). Hoops between flat bands; the bottom, now above, is pushed in."""
    hoop = lambda z, deep=.0058, high=.0130: [(.1350, z - high), (.1343, z - high * .72), (.1350 - deep, z - high * .25), (.1350 - deep, z + high * .25), (.1343, z + high * .72), (.1350, z + high)]
    return [(.0270, .0700), (.0275, .0960), (.0300, .1080), (.0440, .1180), (.0740, .1260), (.0980, .1345), (.1160, .1470), (.1280, .1630), (.1338, .1800)] + hoop(.2160) + hoop(.2540) + \
        hoop(.3860) + hoop(.4200) + [(.1350, .4380), (.1335, .4520), (.1270, .4630), (.1150, .4700), (.1010, .4725), (.0880, .4705), (.0760, .4660), (.0400, .4620), (.0000, .4610)]


def turned(kit, name, slot, line, sides, lods, inward=False, base=0., wear=False, kind=None, seam=None):
    """Something turned on the cooler's axis. seam(angle, radius, z): another radius, where the bottle has a grip."""
    mesh, rows = bmesh.new(), []
    for r, z in line:
        if r < 1e-5: rows.append([mesh.verts.new((0., 0., base + z))])
        else:
            angles = [2. * math.pi * k / sides for k in range(sides)]
            rows.append([mesh.verts.new(((seam(a, r, z) if seam else r) * math.cos(a), (seam(a, r, z) if seam else r) * math.sin(a), base + z)) for a in angles])
    for a, b in zip(rows, rows[1:]):
        for i in range(sides):
            j = (i + 1) % sides
            if len(a) == 1 and len(b) == 1: continue
            quad = [a[0], b[j], b[i]] if len(a) == 1 else [a[i], a[j], b[0]] if len(b) == 1 else [a[i], a[j], b[j], b[i]]
            mesh.faces.new(quad[::-1] if inward else quad)
    return tell(kit._new_object(name, mesh, slot, "metres", "xz"), lods, kind, wear=wear)


def bottle(kit, form, lv, lods, art):
    B = "Prop_BottleBlue"
    if form != "B":
        # The water company's label, on the flat band between the hoops, wherever it came to stand.
        middle, r, high = {"A": -1.95, "C": -1.05}[form], .1354, .0920
        wide = high * 360. / 356. / r
        art.grid("water", lambda u, v: Vector((r * math.cos(middle + (u - .5) * wide), r * math.sin(middle + (u - .5) * wide), BOTTLE + .2745 + .0060 * (u - .5) + high * v)), (12, 5)[lv], 1)
    sides = (48, 20)[lv]
    line = profile(form)
    if lv == 1: line = [p for k, p in enumerate(line) if k in (1, 3, 5, 7, 8, 9, 11, 14, 15, 17, 20, 21, 23, 26, 27, 29, 32, 33, 34, 36, 38, 41)]
    turned(kit, "bottle", B, line, sides, lods, base=BOTTLE)
    # The wall is two millimetres and a half thick: its inside shines as well, and under the water line there is water.
    level = WATER[form]
    inner = [(max(0., r - .0026), z) for r, z in line if z > .128]
    if lv == 1: inner = inner[::2] + inner[-1:]
    wet = [(r - .0006, z) for r, z in inner if z < level] + [(.1318, level - .0010)]
    turned(kit, "bottle inside", B, [p for p in inner if p[1] > level - .02] if lv == 0 else inner, sides, lods, inward=True, base=BOTTLE)
    turned(kit, "water", B, wet + [(.1306, level), (0., level)], sides, lods, base=BOTTLE)
    if lv == 0:
        # The water climbs a little at the wall, and a few bubbles hang under the shoulder.
        ring = [(.1322, level + .0026), (.1312, level + .0008), (.1296, level)]
        turned(kit, "water line", B, ring, sides, lods, inward=True, base=BOTTLE)


def taps(kit, form, lv, lods):
    """Two taps: a flange against the niche, a barrel, a cone that the water leaves, a ring nut and a paddle that fans out."""
    P = colours(form)[0]
    wall = FACE + DEEP
    z = .8180
    sides = (18, 9)[lv]
    for x, slot in ((-.0480, "Prop_PlasticRed"), (.0480, "Prop_PlasticBlue")):
        ahead = lambda r, d: [Vector((x + u, wall - d, z + v)) for u, v in circle(r, sides)]
        Body().rings([ahead(.0100, .0340), ahead(.0100, .0060), ahead(.0172, .0046), ahead(.0180, .0030), ahead(.0180, 0.)]).made(kit, "tap barrel", P, lods, wear=False)
        y = wall - .0360
        down = lambda r, h: [Vector((x + u, y + v, z + h)) for u, v in circle(r, sides)]
        rows = [(.0128, .0170), (.0142, .0150), (.0142, .0040), (.0134, .0020), (.0134, -.0100), (.0098, -.0320), (.0092, -.0330), (.0072, -.0330), (.0070, -.0200)] if lv == 0 else [(.0140, .0170), (.0138, -.0080), (.0096, -.0330), (.0070, -.0330)]
        body = Body().rings([down(r, h) for r, h in rows])
        body.fill(circle(.0128 if lv == 0 else .0140, sides, (x, y)), [], s.top(z + .0170))
        body.made(kit, "tap", P, lods, TOUCHED, wear=False)
        if lv == 0:
            for k in range(12):
                a = 2. * math.pi * k / 12.
                block(kit, "nut rib", P, lambda u, v, w=0., q=a: Vector((x + (.0141 + w) * math.cos(q) - u * math.sin(q), y + (.0141 + w) * math.sin(q) + u * math.cos(q), z + .0095 + v)), (.0028, .0090, .0012), .0008, .0005, 2, lods)
        # The paddle: thin, bent up, as wide at its end as a thumb wants; the hot one has a catch.
        lean = math.radians(26.)
        along = lambda t, u, w: Vector((x + u, y + .0060 - t * math.cos(lean) + w * math.sin(lean), z + .0175 + t * math.sin(lean) + w * math.cos(lean)))
        fan = [(-.0020, .0074), (.0120, .0076), (.0250, .0096), (.0380, .0126), (.0430, .0130)]
        plate = Body()
        bend = lambda t: -.0016 * max(0., (t - .0250) / .0180) ** 2.
        rows = [[along(t, -h, .0032 + bend(t)), along(t, h, .0032 + bend(t)), along(t, h, -.0004 + bend(t)), along(t, -h, -.0004 + bend(t))] for t, h in fan]
        made = [[plate.mesh.verts.new(p) for p in row] for row in rows]
        for a, b in zip(made, made[1:]):
            for i in range(4): plate.mesh.faces.new((a[i], b[i], b[(i + 1) % 4], a[(i + 1) % 4]))
        plate.mesh.faces.new(made[0])
        plate.mesh.faces.new(made[-1][::-1])
        bmesh.ops.recalc_face_normals(plate.mesh, faces=plate.mesh.faces[:])
        plate.made(kit, "paddle", slot, lods, TOUCHED, wear=False)
        if lv == 0:
            for side in (-1., 1.):
                rib = Body()
                rows = [[along(t, side * (h - .0022), .0030 + bend(t)), along(t, side * h, .0030 + bend(t)), along(t, side * h, .0050 + bend(t)), along(t, side * (h - .0016), .0052 + bend(t))] for t, h in fan[1:]]
                made = [[rib.mesh.verts.new(p) for p in row] for row in rows]
                for a, b in zip(made, made[1:]):
                    for i in range(4): rib.mesh.faces.new((a[i], b[i], b[(i + 1) % 4], a[(i + 1) % 4]))
                rib.mesh.faces.new(made[0]); rib.mesh.faces.new(made[-1][::-1])
                bmesh.ops.recalc_face_normals(rib.mesh, faces=rib.mesh.faces[:])
                rib.made(kit, "paddle rib", slot, lods, TOUCHED, wear=False)
            block(kit, "paddle hub", slot, s.top(z + .0166, x, y + .0010), (.0180, .0160, .0070), .0050, .0016, 1, lods)


def front(kit, form, lv, lods, art):
    """The moulded front: a tall niche with a round head, a tray at its foot, two lines across; and the panel below it."""
    SKIN, K, P = colours(form)[0], worn("Prop_PlasticBlack"), worn("Prop_PlasticWhite")
    n = (6, 2)[lv]
    wide = W + .0040
    face = s.front(FACE, 0., 0.)
    mid, tall = (SPLIT + .0012 + HIGH) / 2., HIGH - SPLIT - .0012
    outline = box(wide, tall, .0100, n, (0., mid))
    nw, nh, nz = NICHE
    low, high = nz - nh / 2., nz + nh / 2.
    arch = shape([(-nw / 2., low), (nw / 2., low), (nw / 2., high), (-nw / 2., high)], [.0100, .0100, .0460, .0460], (8, 3)[lv])
    niche = lambda more: arch(-more)
    body = Body()
    edge = .0070
    body.rings(s.bevel(face, outline, edge, (4, 2)[lv]) + [[face(u, v, FACE - FRONT - .0016) for u, v in outline(0.)]])
    # Below the joint hangs a sheet of steel on two screws, painted or clad with a print of walnut; the air goes in through its slots.
    lower, steel = s.front(FACE + .0012, 0., 0.), colours(form)[2]
    slots = [(hole(.2300, .0062, .0030, (4, 1)[lv], (0., .0640 + .0155 * k)), .0140, K, .0010) for k in range(4)] if lv == 0 else ()
    panel(kit, "lower panel", steel, lower, box(wide - .0030, SPLIT - .0012 - LOW, .0050, n, (0., (LOW + SPLIT - .0012) / 2.)), 0., .0028, lv, lods, depth=FACE * -1. + FRONT - .0030, holes=slots)
    if lv == 0:
        for x in (-.1400, .1400): screw(kit, lower, (x, .0440), .0040, lods, turn=x * 11.)
    # The niche: a wide soft lip, walls that close in towards the back, the back.
    lip, steps = .0070, (4, 2)[lv]
    rings = [[face(u, v, -lip * (1. - math.cos(a))) for u, v in niche(lip * (1. - math.sin(a)))] for a in (math.pi / 2. * k / steps for k in range(steps + 1))]
    rings += [[face(u, v, -DEEP + .0120) for u, v in niche(-.0060)], [face(u, v, -DEEP + .0036) for u, v in niche(-.0086)], [face(u, v, -DEEP) for u, v in niche(-.0180)]]
    body.rings(rings, inward=True)
    body.fill(lambda d: outline(edge + d), [lambda d: niche(lip + d)], face)
    body.fill(niche(-.0180), [], face, -DEEP)
    body.made(kit, "front moulding", SKIN, lods)
    if lv == 1:
        for k in range(4): Body().fill(rounded(.2300, .0054, .0024, 1, (0., .0640 + .0155 * k)), [], lower, .0004).made(kit, "front slot", K, lods, VENT, wear=False)
    # Two lines pressed out of the skin under the niche.
    for z in (.5940, .5760): block(kit, "front line", SKIN, face, (.2700, .0070, .0026), .0034, .0024, max(1, lv), lods, (0., z), -.0002)
    # The tray lifts out: a dish with a lip in front, a grille of bars over the dark.
    tw, td, tz = nw - .0160, DEEP + .0020, low + .0010
    near, far = FACE - .0080, FACE + DEEP - .0100
    my, ty = (near + far) / 2., far - near
    rim = s.top(tz + .0200, 0., my)
    dish = Body()
    plan = box(tw, ty, .0120, n)
    dish.rings(s.bevel(rim, plan, .0022, (3, 1)[lv]) + [[rim(u, v, -.0200) for u, v in plan(.0030)]])
    well = hole(tw - .0160, ty - .0160, .0070, n)
    inner = [opening(kit, "tray dark", dish, rim, well, .0150, lv, .0012, K, lods)]
    dish.fill(lambda d: plan(.0022 + d), inner, rim)
    dish.made(kit, "tray", SKIN, lods, TOUCHED)
    GRILLE = worn("Prop_PlasticGrey")
    gw, gd = tw - .0186, ty - .0186
    rest = s.top(tz + .0146, 0., my)
    rim_ = lambda more: rounded(gw + 2. * more, gd + 2. * more, .0060 + more, n)
    moulding(kit, "grille frame", GRILLE, rest, rim_, [(0., -.0030), (0., .0030), (-.0008, .0038), (-.0042, .0038), (-.0050, .0030), (-.0050, -.0030)] if lv == 0 else [(0., -.0030), (0., .0036), (-.0050, .0036), (-.0050, -.0030)], lods, wear=False)
    bars = 21 if lv == 0 else 11
    grid = Body()
    for k in range(bars):
        x, half = (k - (bars - 1) / 2.) * (gw - .0150) / (bars - 1), (.0016, .0026)[lv]
        rows = [[grid.mesh.verts.new(rest(x + u, v, w)) for u, w in ((-half, -.0020), (-half, .0024), (-half * .5, .0032), (half * .5, .0032), (half, .0024), (half, -.0020))] for v in (-gd / 2. + .0030, gd / 2. - .0030)]
        for i in range(5): grid.mesh.faces.new((rows[0][i], rows[0][i + 1], rows[1][i + 1], rows[1][i]))
    for y in (-gd / 6., gd / 6.):
        rows = [[grid.mesh.verts.new(rest(u, y + v, w)) for v, w in ((-.0018, -.0040), (-.0018, -.0006), (.0018, -.0006), (.0018, -.0040))] for u in (-gw / 2. + .0030, gw / 2. - .0030)]
        for i in range(3): grid.mesh.faces.new((rows[0][i], rows[0][i + 1], rows[1][i + 1], rows[1][i])[::-1])
    grid.made(kit, "grille", GRILLE, lods, TOUCHED, wear=False)
    # Lamps, words and the plate over the niche.
    plate = s.front(FACE, 0., .9000)
    # Two small flat lamps, one for the heater and one for the compressor, both out.
    for x, slot in ((.0840, "Prop_SlideLensRed"), (.0960, "Prop_SlideLensGreen")):
        if lv == 0:
            ring = lambda r, o: [plate(u, v, o) for u, v in circle(r, 14, (x, .0016))]
            Body().rings([ring(.0019, .0009), ring(.0024, .0006), ring(.0026, 0.)]).fill(circle(.0019, 14, (x, .0016)), [], plate, .0009).made(kit, "lamp", slot, lods, wear=False)
            moulding(kit, "lamp ring", K, plate, lambda more, c=(x, .0016): circle(.0026 + more, 14, c), [(.0018, 0.), (.0014, .0008), (.0002, .0008), (0., .0001)], lods, wear=False)
    art.flat("hot", plate, (.0210, .0093), (-.0480, .0016), .0003)
    art.flat("cold", plate, (.0210, .0093), (.0480, .0016), .0003)
    art.flat("cooler badge", lower, (.0780, .0130), (-.0980, .5300), .0004)
    paper(kit, "asset tag", lower, {"A": (.1120, .5280), "B": (.1100, .1500), "C": (.1140, .5300)}[form], (.0340, .0130), {"A": -1., "B": 2., "C": .4}[form], P, lods, lv, TAG, own("cooler tag " + form, 2))
    if form == "B": paper(kit, "note", lower, (-.0600, .4400), (.0760, .0760), 3.5, P, lods, lv, NOTE, own("cooler note", 3), .0080, .0004, .6)


def cabinet(kit, form, lv, lods, art):
    """The steel wrapper, the base, the moulded top, and what is behind."""
    (SKIN, STEEL, _), K = colours(form), worn("Prop_PlasticBlack")
    n = (5, 2)[lv]
    zc, tall = (LOW + .0060 + .9200) / 2., .9200 - LOW - .0060
    # One sheet, bent round both rear corners, its front edges turned in behind the moulding.
    r, hw, rear = .0080, W / 2., .1580
    turn = [math.pi / 2. * k / n for k in range(n + 1)]
    path = [(hw - .0120, FRONT), (hw - .0010, FRONT), (hw, FRONT + .0010)] + [(hw - r + r * math.cos(a), rear - r + r * math.sin(a)) for a in turn]
    path += [(-x, y) for x, y in path[::-1]]
    sheet = Body()
    rows = [[sheet.mesh.verts.new((x, y, z)) for x, y in path] for z in (.9200, LOW + .0060)]
    for i in range(len(path) - 1): sheet.mesh.faces.new((rows[0][i], rows[1][i], rows[1][i + 1], rows[0][i + 1]))
    sheet.made(kit, "wrapper", STEEL, lods)
    base = lambda z, inset: [Vector((u, .0020 + v, z)) for u, v in rounded(.3000 - 2. * inset, .2960 - 2. * inset, .0060, max(1, n // 2))]
    Body().rings([base(LOW + .0080, 0.), base(.0070, 0.)], close=True).made(kit, "base", K, lods, None)
    for x in (-.1200, .1200):
        for y in (-.1150, .1200): Body().rings([[Vector((x + u, y + v, z)) for u, v in circle(r, 10)] for r, z in ((.0140, .0070), (.0140, .0016), (.0124, .0002))], close=True).made(kit, "base foot", "Prop_Rubber", lods, wear=False)
    for plane, sign in ((s.right(W / 2., 0., 0.), 1.), (s.left(-W / 2., 0., 0.), -1.)):
        louvres(kit, "side louvre", STEEL, plane, .1500, (.0160, .0320)[lv], (7, 4)[lv], lods, (.0420 * sign, .1400), .0042, VENT, "Prop_Rubber" if lv == 0 else None)
        if lv == 0:
            for v in (.0620, .4700, .8900): screw(kit, plane, (.1440 * sign, v), .0036, lods, turn=v * 9.)
    top(kit, form, lv, lods, SKIN, K)
    back = s.back(.1580, 0., 0.)
    # Behind: an opening for the compressor, the condenser's pipe in bends with wires across it, a plate, a switch, the cord.
    Body().fill(rounded(.2500, .1700, .0060, n, (0., .1560)), [], back, .0004).made(kit, "compressor bay", "Prop_Rubber", lods, wear=False)
    if lv == 0:
        ring = lambda r, z: [Vector((-.0200 + u, .1100 + v, z)) for u, v in circle(r, 20)]
        moulding(kit, "bay rim", STEEL, back, hole(.2500, .1700, .0060, n, (0., .1560)), [(.0030, 0.), (.0024, .0016), (.0004, .0016), (0., .0004)], lods, wear=False)
    y, rows, step, z0, half = .1580 + .0240, 9, .0560, .2960, .1120
    pipe = []
    for k in range(rows):
        z = z0 + step * k
        ends = (-half, half) if k % 2 == 0 else (half, -half)
        pipe += [(ends[0], y, z), (ends[1], y, z)]
        if k < rows - 1:
            way = 1. if ends[1] > 0. else -1.
            pipe += [(ends[1] + way * step / 2. * math.sin(a), y, z + step / 2. * (1. - math.cos(a))) for a in ((math.pi / 4., math.pi / 2., 3. * math.pi / 4.) if lv == 0 else (math.pi / 2.,))]
    s.cable(kit, "condenser pipe", "Prop_Rubber", pipe, .0036, (7, 4)[lv], lods)
    count = 20 if lv == 0 else 8
    for k in range(count):
        x = (k / (count - 1) - .5) * (2. * half - .0060)
        for d in ((-.0042, .0042) if lv == 0 else (.0042,)):
            wire = Body()
            line = [(x - .0008, y + d, z0 - .0160), (x + .0008, y + d, z0 - .0160), (x + .0008, y + d, z0 + step * (rows - 1) + .0160), (x - .0008, y + d, z0 + step * (rows - 1) + .0160)]
            wire.mesh.faces.new([wire.mesh.verts.new(p) for p in line[::-1]])
            wire.made(kit, "condenser wire", "Prop_Rubber", lods, wear=False)
    for x in (-.1080, .1080):
        for z in (z0 + .0280, z0 + step * (rows - 1) - .0280): block(kit, "condenser bracket", "Prop_Rubber", s.back(.1580, 0., 0.), (.0120, .0220, .0240), .0020, .0010, 2, lods, (x, z))
    if lv == 0:
        art.flat("cooler rating", back, (.0800, .0456), (.0900, .8500))
        block(kit, "tank switch", K, back, (.0180, .0280, .0070), .0030, .0014, 1, lods, (-.1000, .8500), kind=TOUCHED)
        for u in (-.1400, .1400):
            for z in (.0620, .4700, .8900): screw(kit, back, (u, z), .0036, lods, turn=u * 30. + z)
    cord = [(.1000, .1500, .0900), (.1000, .1700, .0880), (.1020, .1860, .0600), (.0990, .1960, .0180), (.0820, .2010, .0046), (.0300, .2050, .0040), (-.0400, .2020, .0040), (-.0980, .1930, .0040)]
    s.cable(kit, "power cord", "Prop_Rubber", s.curve(cord, (5, 2)[lv]), .0036, (8, 4)[lv], lods)
    plug = lambda u, v, w=0.: Vector((-.1000 - u * .98 - w * 0., .1920 - u * .17 + v * .98, .0005 + w))
    block(kit, "plug", "Prop_Rubber", plug, (.0300, .0230, .0140), .0060, .0030, max(1, lv), lods, (.0150, 0.))
    if lv == 0:
        for v in (-.0060, .0060): block(kit, "plug blade", "Prop_Chrome", lambda u, q, w=0., o=v: plug(u, o + w, .0070 + q), (.0160, .0060, .0014), .0008, .0004, 2, lods, (.0380, 0.))


def top(kit, form, lv, lods, SKIN, K):
    """The moulded top with a raised ring; the bottle sits in a gasket inside it, and its neck reaches down a pale funnel."""
    n = (6, 2)[lv]
    lid = s.top(0., 0., -.0010)
    outline = box(.3240, .3240, .0200, n)
    sides = (48, 20)[lv]
    ring = lambda more: circle((.1140, .1120)[lv] + more, sides)
    edge = .0130
    body = Body()
    z = TOP
    body.rings([[lid(u, v, z - edge * (1. - math.cos(a))) for u, v in outline(edge * (1. - math.sin(a)))] for a in (math.pi / 2. * k / (4, 2)[lv] for k in range((4, 2)[lv] + 1))] + [[lid(u, v, .9160) for u, v in outline(0.)], [lid(u, v, .9160) for u, v in outline(.0060)]])
    body.fill(lambda d: outline(edge + d), [lambda d: ring(d)], lid, z)
    # The ring rises out of the top with a soft foot, and falls to the gasket.
    wall = [(.1140, z), (.1108, z + .0006), (.1080, z + .0026), (.1062, z + .0060), (.1054, z + .0105), (.1050, z + .0270), (.1030, z + .0300), (.0990, z + .0304), (.0962, z + .0286), (.0950, z + .0240), (.0940, z + .0040)] if lv == 0 else [(.1120, z), (.1052, z + .0060), (.1040, z + .0290), (.0960, z + .0296), (.0940, z + .0040)]
    body.made(kit, "top moulding", SKIN, lods)
    # Round things have no edges between their facets, so these two are not asked to wear.
    round_ = lambda line: [[lid(r * math.cos(2. * math.pi * k / sides), r * math.sin(2. * math.pi * k / sides), h) for k in range(sides)] for r, h in line]
    Body().rings(round_(wall), inward=True).made(kit, "bottle ring", SKIN, lods, TOUCHED, own("cooler top", 0), wear=False)
    gasket, funnel = [(.0956, z + .0200), (.0960, z + .0310), (.0940, z + .0334), (.0890, z + .0320), (.0850, z + .0270)], [(.0850, z + .0270), (.0560, z + .0080), (.0310, z - .0060), (.0300, z - .0500)]
    Body().rings(round_(gasket), inward=True).made(kit, "gasket", "Prop_Rubber", lods, wear=False)
    Body().rings(round_(funnel), inward=True).made(kit, "funnel", SKIN, lods, wear=False)


def cups(kit, form, lv, lods, art):
    """A clear tube on two clamps with paper cups in it, and the last one waiting below."""
    P, W_ = colours(form)[0], worn("Prop_PlasticWhite")
    x, y, sides = W / 2. + .0440, -.0750, (28, 12)[lv]
    z0, z1 = .6060, .8580
    at_ = lambda r, z: [Vector((x + r * math.cos(2. * math.pi * k / sides), y + r * math.sin(2. * math.pi * k / sides), z)) for k in range(sides)]
    tube = Body().rings([at_(.0372, z1), at_(.0372, z0)])
    # Clear, not blue: what stands in it has to read as paper cups.
    tube.made(kit, "cup tube", "Prop_Glass", lods, wear=False)
    # The cap has a knob; the collar below holds the last cup by its rim with small lips.
    cap = [(.0000, z1 + .0080), (.0320, z1 + .0080), (.0386, z1 + .0064), (.0398, z1 + .0036), (.0398, z1 - .0050), (.0374, z1 - .0056)] if lv == 0 else [(.0000, z1 + .0080), (.0380, z1 + .0074), (.0398, z1 + .0030), (.0398, z1 - .0050), (.0374, z1 - .0056)]
    low = [(.0374, z0 + .0060), (.0396, z0 + .0052), (.0398, z0 - .0026), (.0388, z0 - .0044), (.0352, z0 - .0046), (.0344, z0 - .0020)] if lv == 0 else [(.0374, z0 + .0060), (.0398, z0 + .0040), (.0392, z0 - .0044), (.0344, z0 - .0040)]
    G = worn("Prop_PlasticGrey")
    for name, line, finish in (("cup cap", cap, P), ("cup collar", low, G)):
        body = Body()
        rows = [[body.mesh.verts.new(p) for p in (at_(r, z) if r > 0. else [Vector((x, y, z))])] for r, z in line]
        for a, b in zip(rows, rows[1:]):
            for i in range(sides):
                j = (i + 1) % sides
                body.mesh.faces.new((a[0], b[i], b[j]) if len(a) == 1 else (a[i], b[i], b[j], a[j]))
        body.rings([at_(.0374, z0 + .0060), at_(.0374, z0 - .0040)] if name == "cup collar" else [at_(.0374, z1 + .0060), at_(.0374, z1 - .0056)], inward=True)
        if name == "cup cap": body.mesh.faces.new([body.mesh.verts.new(p) for p in at_(.0374, z1 + .0060)][::-1])
        body.made(kit, name, finish, lods, TOUCHED, wear=False)
    # Cups: cones with a rolled rim, one in the other, points down.
    left = {"A": 40, "B": 12, "C": 27}[form]
    dice = random.Random("cups " + form)
    fewer = (16, 8)[lv]                                     # behind the tube nobody counts their sides
    round_ = lambda r, z: [Vector((x + r * math.cos(2. * math.pi * k / fewer), y + r * math.sin(2. * math.pi * k / fewer), z)) for k in range(fewer)]
    first = z0 - .0800                                      # the last cup hangs by its rim, and nearly all of it is free
    cone, tips = Body(), [first]
    step = .0058
    while len(tips) < left: tips.append(tips[-1] + step + dice.uniform(-.0008, .0008))
    tips = [t for t in tips if t + .0820 < z1 - .004]
    for k, tip in enumerate(tips):
        rim = tip + .0820
        rows = [(.0322, rim - .0010), (.0336, rim), (.0340, rim - .0016), (.0330, rim - .0028)] if lv == 0 else [(.0338, rim)]
        rows += [(.0330 - (.0330 * .0072 / .0792 if k else .0330), rim - .0028 - (.0072 if k else .0792))]
        rings = []
        for r, z in rows: rings.append(round_(max(r, .0006), z))
        cone.rings(rings)
        if k: cone.rings([round_(.0322, rim - .0010) if lv == 0 else rings[0], round_(.0296, rim - .0105)], inward=True)
        if k in (0, len(tips) - 1): cone.rings([round_(.0322, rim - .0010), round_(.0040, tip + .0120)], inward=True)
    cone.made(kit, "cups", W_, lods, None, own("cooler cups", 0), wear=False)
    # Two clamps hold the tube to the flank, each with two screws.
    for z in (z1 - .0240, z0 + .0240):
        grip = s.right(W / 2., y, z)
        block(kit, "clamp plate", P, grip, (.0420, .0300, .0036), .0050, .0012, max(1, lv), lods)
        block(kit, "clamp arm", P, grip, (.0160, .0140, .0100), .0030, .0012, max(1, lv), lods, (0., 0.), .0010)
        hoop = Body()
        arc = [math.radians(a) for a in range(0, 360, (15, 40)[lv])]
        rows = [[Vector((x + r * math.cos(a), y + r * math.sin(a), z + h)) for a in arc] for r, h in ((.0374, .0060), (.0392, .0054), (.0392, -.0054), (.0374, -.0060))]
        hoop.rings(rows)
        hoop.rings([rows[0], rows[-1]], inward=True)
        hoop.made(kit, "clamp hoop", P, lods, wear=False)
        if lv == 0:
            for u in (-.0150, .0150): screw(kit, lambda a, b, o=0., g=grip: g(a, b, o + .0036), (u, .0), .0026, lods, turn=u * 90.)


def cooler(kit, form):
    use(kit)
    data = s.dress(kit, "Kit_WaterCooler")
    for lv, lods in ((0, "0"), (1, "1")):
        art = Print(at)
        cabinet(kit, form, lv, lods, art)
        front(kit, form, lv, lods, art)
        taps(kit, form, lv, lods)
        cups(kit, form, lv, lods, art)
        bottle(kit, form, lv, lods, art)
        art.made(kit, "prints", ART, lods)
    stands(kit)
    s.fits(kit, data)


def build_WaterCooler(kit): cooler(kit, "A")
def build_WaterCooler__B(kit): cooler(kit, "B")
def build_WaterCooler__C(kit): cooler(kit, "C")
