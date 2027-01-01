"""What the renovation crew left behind, for the Unreal build only: a step stool of oak, a pail of joint compound, a roller tray, a carton of
carpet tiles. Each is put together the way the real one is: treads housed in the stringers with a tie rod under them, a moulded pail with
ribs, ears and a bail that hooks into them, a pressed tray with a rolled rim, a carton of two liners with a flute between.

Unity's sizes, collision, stands and heaps stay (Tools/Blender/frontrooms_kit/assets/{step_stool,trans_*}.py). The drop cloth is in
unreal_home_cloth.py. What was looked up is in the job's research.md.
"""
import math
import random

import bmesh
from mathutils import Matrix, Vector, noise

import kitlib
import unreal_shapes as s
from unreal_shapes import Body, cable, curve, rounded, tell
from unreal_home_wood import LEVELS, STEEL, blob, board, drip, grain, moulding, plug, screw, sheet, shift, splash, turned
from unreal_wear import PLAIN, TOUCHED, own, use, worn

MODELS = {"step_stool": ("Kit_StepStool", "ABC"), "trans_bucket": ("Kit_TransBucket", "ABC"), "trans_paint_tray": ("Kit_TransPaintTray", "AB"), "trans_tile_box": ("Kit_TransTileBox", "AB")}
SMOOTH_ANGLE = 34.
VARIANTS = {}
OAK, MUD, PAINT, TIN, BLUE, TAPE = "Prop_WoodOak", "Prop_Compound", "Prop_PaintWet", "Prop_DoorSlatGalv", "Prop_PlasticBlue", "Prop_TapeBeige"
TILE, NAP, CARD, INK = "Office_CarpetTile_Loose", "Prop_RollerNap", "Prop_Cardboard", "Prop_StencilBlack"
for _slot, _look, _rough in ((MUD, (.74, .73, .68), .85), (PAINT, (.36, .37, .31), .25), (TIN, (.38, .39, .39), .45), (BLUE, (.03, .09, .24), .5), (TAPE, (.57, .45, .27), .7), (TILE, (.07, .09, .11), .9),
                            (NAP, (.60, .60, .54), .95), (CARD, (.42, .29, .16), .85), (INK, (.02, .02, .02), .8), ("Prop_Aluminium", (.5, .5, .5), .4)):
    kitlib.register_slot(_slot, _look, _rough)


# ------------------------------------------------------------ the step stool
W, D, H, T, TOP_T, SPLAY = .45, .50, 1., .022, .024, 2.
TOP = H - TOP_T
FEET, TREADS, NOSING = ((-D / 2., -.045), (D / 2., .150)), (.335, .668), .014


def stool(kit, form):
    use(kit)
    grain(kit)
    data = s.dress(kit, "Kit_StepStool")
    dice = random.Random("stool" + form)
    lean = lambda k: (FEET[k][1] - FEET[k][0]) / TOP
    front = lambda z: FEET[0][0] + lean(0) * z
    rear = lambda z: FEET[1][0] + lean(1) * z
    inner = lambda z: W / 2. - z * math.tan(math.radians(SPLAY)) - T
    frames = {side: Matrix.Translation((side * (W / 2. - T / 2.), 0., 0.)) @ Matrix.Rotation(math.radians(-side * SPLAY), 4, "Y") for side in (-1, 1)}

    def face(side, out=True):
        """The outer (or inner) face of a side frame: along y, up."""
        m, sign = frames[side], side if out else -side
        return lambda u, v, w=0.: m @ Vector((sign * (T / 2. + w), u, v)) if sign > 0 else m @ Vector((sign * (T / 2. + w), -u, v))

    def spot(side, y, out=True): return y if (side if out else -side) > 0 else -y

    for lv, lods in LEVELS:
        for side in (-1, 1):
            for k, (name, width, sign) in enumerate((("front stringer", .100, 1.), ("rear leg", .056, -1.))):
                a = math.atan(lean(k))
                mid = (FEET[k][0] + FEET[k][1]) / 2. + sign * width / math.cos(a) / 2.
                turn = Matrix(((0., 0., -1., 0.), (math.sin(a), math.cos(a), 0., mid), (math.cos(a), -math.sin(a), 0., TOP / 2.), (0., 0., 0., 1.)))
                board(kit, name, OAK, (TOP / math.cos(a) + .0022, width, T), frames[side] @ turn, .0024, lv, lods, ((math.tan(a), 0.),) * 2, tree=f"{side}{k}", soft=.0006)
            # The low rail of a side, screwed to the inside of both.
            z = .135
            y0, y1 = front(z) + .020, rear(z) - .020
            rail = frames[side] @ shift((-side * (T / 2. + .0085), (y0 + y1) / 2., z), (0., 0., 90.)) @ Matrix.Rotation(math.pi / 2., 4, "X")
            board(kit, "side rail", OAK, (y1 - y0, .045, .016), rail, .002, lv, lods, tree=str(side))
            plane = face(side, False)
            for y in (y0 + .030, y0 + .052, y1 - .022):
                screw(kit, lambda u, v, w=0.: plane(u, v, w + .0165), (spot(side, y, False), z + dice.uniform(-.008, .008)), .0040, STEEL, lv, lods, dice.uniform(0., 180.))
        deep = .100 / math.cos(math.atan(lean(0))) + NOSING + .004
        for n, top in enumerate(TREADS):
            y0, half, th = front(top) - NOSING, inner(top - .011) + .006, .022
            line = [(y0 + deep, top - th + .002), (y0 + deep - .002, top - th), (y0 + .005, top - th)]
            line += [(y0 + .011 - .011 * math.sin(a), top - th / 2. - .011 * math.cos(a)) for a in (math.pi * (k + 1) / 8. for k in range(7))] if lv == 0 else [(y0, top - th + .006), (y0, top - .006), (y0 + .005, top)]
            if lv == 0:
                # Five grooves so that a shoe does not slide.
                for k in range(5):
                    g = y0 + .018 + .0095 * k
                    line += [(g - .0014, top), (g - .0007, top - .0016), (g + .0007, top - .0016), (g + .0014, top)]
            line += [(y0 + deep - .002, top), (y0 + deep, top - .002)]
            moulding(kit, "tread", OAK, line, 2. * half, Matrix.Identity(4), lv, lods, tree=str(n))
            # A rod below it holds the sides together; its nuts stand on washers outside.
            ry, rz = y0 + deep * .52, top - th - .011
            cable(kit, "tie rod", STEEL, [(-inner(rz) - .002, ry, rz), (inner(rz) + .002, ry, rz)], .0030, (10, 5)[lv], lods)
            for side in (-1, 1):
                out, m = face(side), frames[side]
                turn = m @ shift((side * T / 2., ry, rz), (0., side * 90., 0.))
                turned(kit, "washer", STEEL, [(.0088, 0.), (.0088, .0009), (.0080, .0013)], turn, (20, 8)[lv], lods, wear=False, caps=(False, True))
                if lv == 0:
                    turned(kit, "nut", STEEL, [(.0052, .0012), (.0052, .0040), (.0044, .0046)], turn @ shift(rot=(0., 0., dice.uniform(0., 60.))), 6, lods, wear=False, caps=(False, True))
                    turned(kit, "rod end", STEEL, [(.0029, .0040), (.0029, .0056), (.0020, .0062)], turn, 10, lods, wear=False, caps=(False, True))
                    for y in (y0 + .038, y0 + deep - .024): plug(kit, OAK, out, (spot(side, y), top - th / 2.), tree=f"{n}{side}{y:.3f}", turn=dice.uniform(0., 180.))
        for z, high in ((.22, .050), (TOP - .036, .060)):
            half, y = inner(z) + .002, rear(z) - .028
            board(kit, "stretcher", OAK, (2. * half, high, .018), shift((0., y, z), (90. - math.degrees(math.atan(lean(1))), 0., 0.)), .002, lv, lods, tree=str(z))
            if lv == 0:
                for side in (-1, 1): screw(kit, face(side), (spot(side, y), z + dice.uniform(-.004, .004)), .0040, STEEL, 0, lods, dice.uniform(0., 180.))
        # Two cleats under the top, and the top itself: two boards, glued; the back one has a slot for the hand.
        half, y0, y1 = inner(TOP) + T + .012, FEET[0][1] - .025, FEET[1][1] + .012
        for side in (-1, 1):
            board(kit, "cleat", OAK, (.135, .022, .020), shift((side * (inner(TOP) - .0125), (y0 + y1) / 2. - .004, TOP - .0113), (0., 0., 90.)), .002, lv, lods, tree=str(side))
        seam = y0 + .118
        line = [(seam, TOP + .0006), (seam - .0006, TOP), (y0 + .006, TOP)]
        line += [(y0 + .012 - .012 * math.sin(a), TOP + .012 - .012 * math.cos(a)) for a in (math.pi * (k + 1) / 10. for k in range(9))] if lv == 0 else [(y0, TOP + .007), (y0, TOP + .017), (y0 + .006, H)]
        line += [(seam - .0007, H), (seam, H - .0007)]
        moulding(kit, "top front", OAK, line, 2. * half, Matrix.Identity(4), lv, lods, tree="a", ease=.0018)
        wide, slot_y = y1 - seam, y1 - .045 - (seam + y1) / 2.
        sheet(kit, "top back", OAK, lambda d: rounded(2. * half - 2. * d, wide - 2. * d, .0016, (2, 1)[lv]), [s.hole(.115, .030, .0148, (7, 2)[lv], (0., slot_y))],
              s.top(H, 0., (seam + y1) / 2.), TOP_T, lv, lods, .0016, tree="b")
        if lv == 0:
            for side in (-1, 1):
                for y in (y0 + .050, y0 + .098, y1 - .028): plug(kit, OAK, s.top(H), (side * (inner(TOP) + T / 2.), y), .0056, tree=f"top{side}{y:.3f}", turn=dice.uniform(0., 180.))
        if form != "A": splatter(kit, form, lv, lods, random.Random("splash" + form), front, deep, (y0, y1, half))
    for part in kit.parts: part["fr_stands"] = True
    s.fits(kit, data)


def splatter(kit, form, lv, lods, dice, front, deep, top):
    """Somebody worked from it: drops on the steps, a run over an edge, the ring of a can."""
    y0, y1, half = top
    slot = MUD if form == "B" else PAINT
    places = [(s.top(H), dice.uniform(-half * .85, half * .85), dice.uniform(y0 + .02, y0 + .13)) for _ in range(9)]
    for z in TREADS:
        places += [(s.top(z), dice.uniform(-.15, .15), front(z) + deep * dice.uniform(.55, .82)) for _ in range(6)]
    for k, (plane, x, y) in enumerate(places):
        dice = random.Random(f"drop {form} {k}")                 # the same drop at every distance
        size = dice.choice((.0022, .0032, .0045, .0070, .0110))
        if lv and size < .005: continue
        blob(kit, "drop", slot, splash(dice, (x, y), size, (14, 7)[lv], dice.uniform(1., 1.5), turn=dice.uniform(0., 3.)), plane, .0006 + size * .03, lods)
    dice = random.Random("runs")
    if form == "B":
        # It ran over the edge of the top and dried there.
        for x, wide, long in ((-.088, .010, .0190), (-.071, .005, .0110), (.102, .006, .0160)):
            plane = s.front(y0, x, H - .004)
            blob(kit, "run", slot, [(wide * .5 * math.cos(a) * (1. + .5 * max(0., math.sin(a))), -long / 2. + long / 2. * math.sin(a)) for a in (2. * math.pi * k / (16, 8)[lv] for k in range((16, 8)[lv]))], plane, .0016, lods)
            blob(kit, "run top", slot, splash(dice, (x, y0 + .012), wide * 1.2, (16, 8)[lv]), s.top(H), .0011, lods)
    else:
        # The ring of a paint can, broken where it stood uneven.
        cx, cy, r = .055, y0 + .092, .0835
        for a0, a1 in ((.3, 1.9), (2.2, 2.9), (3.6, 5.4)):
            n = (14, 5)[lv]
            arc = [a0 + (a1 - a0) * k / n for k in range(n + 1)]
            wide = [.0013 + .0011 * abs(noise.noise(Vector((a * 2., 1., 7.)))) for a in arc]
            body = Body()
            rows = [[body.mesh.verts.new(Vector((cx + (r + o * w) * math.cos(a), cy + (r + o * w) * math.sin(a), H + up))) for o, up in ((1., 0.), (.4, .0005), (-.4, .0005), (-1., 0.))] for a, w in zip(arc, wide)]
            rows = [row for row in rows if max(v.co.y for v in row) < y1 - .004 and max(abs(v.co.x) for v in row) < half - .004]
            for a, b in zip(rows, rows[1:]):
                for i in range(3): body.mesh.faces.new((a[i], b[i], b[i + 1], a[i + 1]))
            body.made(kit, "ring of a can", slot, lods, wear=False)


def build_StepStool(kit): stool(kit, "A")
def build_StepStool__B(kit): stool(kit, "B")
def build_StepStool__C(kit): stool(kit, "C")


# ------------------------------------------------------------ the pail
RIM = .3705


def outside(z): return .1290 + .0185 * max(0., min(1., (z - .010) / .285))


def round_pail(out=0., turn=0.):
    """The outside of the pail as a plane: metres round it from the front, metres up."""
    def at(u, v, w=0.):
        r = outside(v) + w + out
        a = -math.pi / 2. + math.radians(turn) + u / outside(v)
        return Vector((r * math.cos(a), r * math.sin(a), v))
    return at


def pail(kit, form):
    use(kit)
    data = s.dress(kit, "Kit_TransBucket")
    white, black, wire = worn("Prop_PlasticWhite"), worn("Prop_PlasticBlack"), "Prop_Aluminium"
    dice = random.Random("pail" + form)
    fill = {"A": .262, "B": .300, "C": .196}[form]
    wall = .0023
    for lv, lods in LEVELS:
        sides = (44, 28)[lv]
        # Outside: a foot ring, the taper, three ribs, a neck, the rolled rim. Inside down to what is left in it.
        foot = [(.100, .0045), (.1185, .0045), (.1205, .0008), (.1225, 0.), (.1262, .0008), (.1284, .0045), (.1291, .0100), (.1291, .0160), (outside(.02), .0200)] if lv == 0 else [(.100, .004), (.1205, .002), (.1225, 0.), (.1284, .004), (.1291, .010)]
        body = [(outside(z), z) for z in ((.08, .15, .22, .2745) if lv == 0 else (.15, .2745))]
        ribs = []
        for z, r in ((.2790, .1538), (.3020, .1545), (.3250, .1552)):
            o = outside(z)
            ribs += [(o + .0006, z - .0022), (r - .0012, z - .0016), (r, z - .0008), (r, z + .0008), (r - .0012, z + .0016), (o + .0006, z + .0022)] if lv == 0 else [(o, z - .002), (r, z - .001), (r, z + .001), (o, z + .002)]
        rim = [(.1482, .3440), (.1560, .3462), (.1577, .3478), (.1580, .3600), (.1572, .3660), (.1548, .3696), (.1515, RIM), (.1478, .3694), (.1460, .3655), (.1452, .3580)] if lv == 0 else [(.1482, .344), (.1578, .347), (.1578, .363), (.1515, RIM), (.1455, .362)]
        # Under a lid the inside of the rim keeps clear of the lid's own well.
        if form == "B": rim = [(r if r > .1500 or z < .350 else .1492 if z > .368 else .1484, z) for r, z in rim]
        inside = [(outside(z) - wall, z) for z in (.330, fill - .006)]
        turned(kit, "pail", "Prop_PlasticWhite", foot + body + ribs + rim + inside, Matrix.Identity(4), sides, lods, caps=(True, False), wear=lv == 0)
        # Webs between the ribs, as every mould of this kind has them.
        if lv == 0:
            for k in range(18):
                a = 2. * math.pi * (k + .5) / 18.
                if min(abs(math.cos(a) - 1.), abs(math.cos(a) + 1.)) < .012: continue
                turn = Matrix.Rotation(a, 4, "Z")
                for z0, z1 in ((.2800, .3010), (.3030, .3240)):
                    board_ = [(.1470, z0), (.1534, z0), (.1534, z1), (.1470, z1)]
                    mesh = bmesh.new()
                    rows = [[mesh.verts.new(turn @ Vector((r, y, z))) for r, z in board_] for y in (-.0009, .0009)]
                    for i in range(4): mesh.faces.new((rows[0][i], rows[0][(i + 1) % 4], rows[1][(i + 1) % 4], rows[1][i]))
                    mesh.faces.new(rows[0][::-1]); mesh.faces.new(rows[1])
                    bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces[:])
                    tell(kit._new_object("web", mesh, white, "metres", "xz"), lods, wear=False)
        # The ears: a boss with a hole, and the wire that turns into it.
        back = form == "B"
        reach, drop = (.1535, .112) if not back else (.1452, .150)
        for side in (-1, 1):
            at = Matrix.Translation((side * .1485, 0., .3135)) @ Matrix.Rotation(side * math.pi / 2., 4, "Y")
            turned(kit, "ear", "Prop_PlasticWhite", [(.0170, -.0022), (.0165, .0050), (.0150, .0064), (.0072, .0064), (.0062, .0056), (.0060, -.002)] if lv == 0 else [(.0170, -.0022), (.0160, .0060)], at, (22, 8)[lv], lods, caps=(False, lv > 0), kind=PLAIN)
            if lv == 0: turned(kit, "ear hole", "Prop_SteelBlack", [(.0062, .0008), (.0001, .0008)], at, 14, lods, caps=(False, False), wear=False)
        arc, n = [], (22, 10)[lv]
        sign = 1. if back else -1.
        arc += [Vector((.1500, 0., .3135)), Vector((.1560, 0., .3135)), Vector((.1586, sign * .0015, .3125))]
        for i in range(1, n):
            p = math.pi * i / n
            arc.append(Vector((.1592 * math.cos(p), sign * (.004 + reach * math.sin(p) ** .92), .3120 - drop * math.sin(p) ** 1.05)))
        arc += [Vector((-.1586, sign * .0015, .3125)), Vector((-.1560, 0., .3135)), Vector((-.1500, 0., .3135))]
        cable(kit, "bail", wire, arc, .0021, (6, 4)[lv], lods)
        # The grip: two halves of a tube that clip over the wire, with rings for the fingers.
        y, z = sign * (.004 + reach), .3120 - drop
        line = [(.0030, -.0560), (.0098, -.0560), (.0112, -.0545)]
        if lv == 0:
            for k in range(9):
                x = -.046 + .0115 * k
                line += [(.0112, x - .0032), (.0122, x - .0014), (.0122, x + .0014), (.0112, x + .0032)]
        line += [(.0112, .0545), (.0098, .0560), (.0030, .0560)]
        turned(kit, "grip", "Prop_PlasticWhite", line, Matrix.Translation((0., y + sign * .0006, z)) @ Matrix.Rotation(math.pi / 2., 4, "Y"), (14, 6)[lv], lods, kind=TOUCHED, caps=(False, False))
        mud(kit, form, fill, wall, lv, lods, sides)
        label(kit, lv, lods, 40. if form == "A" else -14. if form == "B" else 150.)
        if form == "A": knife(kit, Matrix.Translation((.018, .048, fill + .001)) @ Matrix.Rotation(math.radians(-97.), 4, "Z") @ Matrix.Rotation(math.radians(-32.), 4, "Y"), lv, lods, True)         # the handle clears the rim
        elif form == "B": lid(kit, lv, lods, dice)
        else: paddle(kit, fill, lv, lods)
    for part in kit.parts: part["fr_tree"] = part.get("fr_tree", "")
    s.fits(kit, data, .005)


def mud(kit, form, fill, wall, lv, lods, sides):
    """Joint compound: worked with a paddle, scooped with a knife, dried on the wall in a skin that ends ragged."""
    dice = random.Random("mud" + form)
    if form != "B":
        rings, r0 = (12, 5)[lv], outside(fill) - wall
        seed = dice.uniform(0., 50.)

        def high(x, y):
            r, a = math.hypot(x, y) / r0, math.atan2(y, x)
            z = .0042 * math.sin(2. * a + 24. * r + 1.4 * noise.noise(Vector((x * 14., y * 14., seed)))) * max(0., 1. - r) ** .35 * min(1., r * 3.)
            z += .0060 * noise.noise(Vector((x * 11., y * 11., seed + 4.))) + .0024 * noise.noise(Vector((x * 46., y * 46., seed)))
            # Two pulls of the knife: a flat trough with a ridge at either side and a curl at its end.
            for cx, cy, turn, long, wide in ((-.022, -.050, .5, .085, .058), (.052, .030, 2.1, .060, .050)):
                u = (x - cx) * math.cos(turn) + (y - cy) * math.sin(turn)
                v = -(x - cx) * math.sin(turn) + (y - cy) * math.cos(turn)
                k = max(0., 1. - abs(u / long) ** 4)
                edge = abs(v) / (wide / 2.)
                z += (-.85 * z - .0100 * (1. - .25 * u / long)) * k * max(0., 1. - edge ** 4)
                z += .0055 * k * math.exp(-((edge - 1.12) / .22) ** 2)
                z += .0060 * math.exp(-((u - long) / .018) ** 2) * max(0., 1. - edge ** 4)
            return fill + z + .006 * max(0., r - .86) / .14

        mesh = bmesh.new()
        rows = [[mesh.verts.new((0., 0., high(0., 0.)))]]
        for i in range(1, rings + 1):
            r = r0 * (i / rings) ** .9 + (.0004 if i == rings else 0.)
            rows.append([mesh.verts.new((r * math.cos(a), r * math.sin(a), high(r * math.cos(a), r * math.sin(a)))) for a in (2. * math.pi * k / sides for k in range(sides))])
        for k in range(sides): mesh.faces.new((rows[0][0], rows[1][k], rows[1][(k + 1) % sides]))
        for a, b in zip(rows[1:], rows[2:]):
            for k in range(sides): mesh.faces.new((a[k], b[k], b[(k + 1) % sides], a[(k + 1) % sides]))
        tell(kit._new_object("compound", mesh, MUD, "metres", "xz"), lods, wear=False)
        # What dried on the wall: thick below, scraped off in strokes, gone towards the rim.
        mesh, rows = bmesh.new(), []
        levels = (6, 3)[lv]
        for k in range(sides):
            a = 2. * math.pi * k / sides
            c, n = math.cos(a), math.sin(a)
            reach = (RIM - .008 - fill) * max(.14, min(1., .40 + .42 * noise.noise(Vector((c * 1.3, n * 1.3, seed))) + .07 * noise.noise(Vector((c * 4., n * 4., seed)))))
            row = []
            for j in range(levels + 1):
                t = j / levels
                z = fill - .004 + reach * t
                lump = .0016 + .0016 * noise.noise(Vector((c * 9., n * 9., z * 40. + seed)))
                thick = lump * (1. - t ** 3) - (.0006 if j == levels else 0.)
                r = outside(min(z, .29)) - wall - thick + (.0 if z < .29 else (z - .29) * .02)
                row.append(mesh.verts.new((r * c, r * n, z)))
            rows.append(row)
        for a, b in zip(rows, rows[1:] + rows[:1]):
            for j in range(levels): mesh.faces.new((a[j], a[j + 1], b[j + 1], b[j]))
        tell(kit._new_object("dried skin", mesh, MUD, "metres", "xz"), lods, wear=False)
    # Where the knife is wiped: lumps on the rim, and runs down the outside.
    around = {"A": (-62., -48., -70., 24., 133.), "B": (38., 62., 160.), "C": (-140., -118., 20., 52., 96.)}[form]
    for deg in around:
        a, long = math.radians(deg), dice.uniform(.018, .040)
        if form != "B":
            def over(u, v, w=0., a=a):
                t = a + u / .152
                p = v / .0085                                            # over the round of the rim, from the inside out
                r, z = .1518 + .0058 * math.sin(p), .3645 + .0058 * math.cos(p)
                return Vector(((r + w * math.sin(p)) * math.cos(t), (r + w * math.sin(p)) * math.sin(t), z + w * math.cos(p)))
            blob(kit, "lump", MUD, splash(dice, (0., 0.), long * .5, (16, 8)[lv], 1., .5), lambda u, v, w=0.: over(u, v * .0105 / (long * .5), w), dice.uniform(.0014, .0028), lods)
        deep, wide = dice.uniform(.030, .110), dice.uniform(.004, .009)
        skin = round_pail(0., deg + 90.)
        bottom = .272
        shape = [(wide * (.45 + .55 * max(0., -math.sin(t))) * math.cos(t), bottom - deep / 2. + deep / 2. * math.sin(t)) for t in (2. * math.pi * k / (18, 8)[lv] for k in range((18, 8)[lv]))]
        blob(kit, "run", MUD, shape, skin, .0017, lods)


def label(kit, lv, lods, turn):
    """Printed on the pail, in one colour, a little askew with the mould."""
    skin = round_pail((.00025, .0012)[lv], turn)
    for z, high in ((.2130, .0270), (.0560, .0070)):
        mesh, n = bmesh.new(), (22, 14)[lv]
        rows = [[mesh.verts.new(skin(.262 * (k / n - .5), v)) for v in (z - high / 2., z + high / 2.)] for k in range(n + 1)]
        for a, b in zip(rows, rows[1:]): mesh.faces.new((a[0], b[0], b[1], a[1]))
        tell(kit._new_object("printed band", mesh, BLUE, "metres", "xz"), lods, wear=False)
    more = dict(lods=lods, resolution=(2, 1)[lv])
    if lv == 0: s.letters(kit, "print", "READY MIXED", .0185, skin, worn("Prop_PlasticWhite"), at=(0., .2128), out=.0003, spacing=1.06, **more)
    s.letters(kit, "print", "JOINT", .0420, skin, BLUE, at=(0., .1720), out=.0002, **more)
    s.letters(kit, "print", "COMPOUND", .0420, skin, BLUE, at=(0., .1330), out=.0002, **more)
    if lv == 0:
        s.letters(kit, "print", "ALL PURPOSE  \u2022  TAPING AND FINISHING", .0092, skin, BLUE, at=(0., .1020), out=.0002, font="RobotoCondensed/RobotoCondensed-Bold.ttf", **more)
        s.letters(kit, "print", "KEEP FROM FREEZING", .0066, skin, BLUE, at=(-.070, .0800), out=.0002, resolution=1)
        s.letters(kit, "print", "NET 4.5 U.S. GAL  (17.0 L)", .0066, skin, BLUE, at=(.066, .0800), out=.0002, resolution=1)


def knife(kit, place, lv, lods, dirty):
    """A six inch taping knife: x from its edge to the end of its handle, z up."""
    steel, black = "Prop_Aluminium", worn("Prop_PlasticBlack")
    spin = place.to_3x3()
    plane = lambda u, v, w=0.: place @ Vector((u, v, w))
    half = .0762
    blade = [(0., -half + .002), (.002, -half), (.026, -half), (.050, -.060), (.082, -.030), (.096, -.0155), (.118, -.0125), (.118, .0125), (.096, .0155), (.082, .030), (.050, .060), (.026, half), (.002, half), (0., half - .002)]
    for side, sign in ((plane, 1.), (lambda u, v, w=0.: place @ Vector((u, v, -w)), -1.)):
        Body().fill(blade, [], side, .0004).made(kit, "blade", steel, lods, wear=False)
    # The handle: a bolster, a waist for the hand, a steel cap to knock nails in.
    rows, steps = [], (5, 2)[lv]
    for x, w, t in ((.100, .0200, .0080), (.103, .0262, .0120), (.112, .0284, .0140), (.130, .0262, .0158), (.160, .0236, .0170), (.190, .0262, .0178), (.212, .0290, .0176), (.222, .0288, .0170)):
        rows.append([plane(x, y, z) for y, z in rounded(w, t, t * .42, steps)])
    body = Body()
    made = [[body.mesh.verts.new(p) for p in ring] for ring in rows]
    for a, b in zip(made, made[1:]):
        for i in range(len(a)): body.mesh.faces.new((a[i], a[(i + 1) % len(a)], b[(i + 1) % len(a)], b[i]))
    body.mesh.faces.new(made[0][::-1]); body.mesh.faces.new(made[-1])
    bmesh.ops.recalc_face_normals(body.mesh, faces=body.mesh.faces[:])
    body.made(kit, "handle", black, lods, TOUCHED)
    body = Body()
    body.rings([[plane(x, y, z) for y, z in rounded(w, t, t * .40, steps)] for x, w, t in ((.2300, .0262, .0150), (.2292, .0290, .0172), (.2215, .0294, .0176))])
    body.mesh.faces.new([body.mesh.verts.new(plane(.2300, y, z)) for y, z in rounded(.0262, .0150, .0060, steps)])
    bmesh.ops.remove_doubles(body.mesh, verts=body.mesh.verts[:], dist=3e-5)
    bmesh.ops.recalc_face_normals(body.mesh, faces=body.mesh.faces[:])
    inside = plane(.2200, 0., 0.)
    if sum(f.normal.dot(f.calc_center_median() - inside) for f in body.mesh.faces) < 0.: bmesh.ops.reverse_faces(body.mesh, faces=body.mesh.faces[:])
    body.made(kit, "cap", steel, lods, wear=False)
    if lv == 0:
        for x in (.124, .198):
            for sign in (1., -1.): turned(kit, "rivet", steel, [(.0032, .0055), (.0032, .0087 if x > .15 else .0078), (.0022, .0092 if x > .15 else .0082)], place @ Matrix.Translation((x, 0., 0.)) @ Matrix.Rotation(0. if sign > 0 else math.pi, 4, "X"), 12, lods, wear=False)
    if dirty:
        dice = random.Random("knife")
        for side, at, size in ((plane, (.046, .012), .026), (plane, (.030, -.046), .013), (lambda u, v, w=0.: place @ Vector((u, v, -w)), (.048, .0), .030)):
            blob(kit, "compound on the blade", MUD, splash(dice, at, size, (20, 8)[lv], 1.2, .38, 1.4), lambda u, v, w=0., side=side: side(u, v, w + .0004), .0042, lods)


def lid(kit, lv, lods, dice):
    """The lid pressed on again, one side not quite down; the knife left on it."""
    dice = random.Random("lid")
    tilt = Matrix.Translation((0., 0., RIM - .0125)) @ Matrix.Rotation(math.radians(-.35), 4, "X") @ Matrix.Rotation(math.radians(.25), 4, "Y")
    line = [(.1584, -.0120), (.1602, -.0110), (.1606, .0080), (.1596, .0118), (.1560, .0136), (.1500, .0140), (.1474, .0130), (.1462, .0100), (.1456, .0062), (.1436, .0046), (.1120, .0046), (.1104, .0054), (.1040, .0054), (.1024, .0046), (.0300, .0046), (.0288, .0038), (.0001, .0038)]
    if lv: line = [(.1602, -.012), (.1604, .009), (.1560, .0138), (.1480, .0134), (.1440, .0046), (.0001, .0046)]
    turned(kit, "lid", "Prop_PlasticWhite", line, tilt, (52, 28)[lv], lods, caps=(False, False), wear=lv == 0)
    if lv == 0:
        # The skirt is cut so that it can be torn open.
        for k in range(16):
            a = 2. * math.pi * (k + .4) / 16.
            plane = lambda u, v, w=0., a=a: tilt @ Vector(((.1605 + w) * math.cos(a + u / .16), (.1605 + w) * math.sin(a + u / .16), v))
            Body().fill([(-.0007, -.0115), (.0007, -.0115), (.0007, -.0010), (-.0007, -.0010)], [], plane, .0003).made(kit, "slit", worn("Prop_SteelBlack"), lods, wear=False)
    # It lies on the edge of its blade and on the bolster of its handle.
    knife(kit, tilt @ Matrix.Translation((.062, .096, .0052)) @ Matrix.Rotation(math.radians(-118.), 4, "Z") @ Matrix.Rotation(math.radians(-3.5), 4, "Y"), lv, lods, True)
    flat = lambda u, v, w=0.: tilt @ Vector((u, v, .0046 + w))
    for at, size in (((-.060, .050), .020), ((-.082, .018), .006), ((-.030, -.078), .011), ((.085, .040), .005)):
        blob(kit, "compound on the lid", MUD, splash(dice, at, size, (22, 9)[lv], 1.25, .5), flat, .0022 + size * .06, lods)


def paddle(kit, fill, lv, lods):
    """A stirring stick, stuck in what is left and leaning on the rim."""
    a = Vector((.030, .060, fill - .008))
    b = Vector((-.064, -.140, .3772))                    # its underside touches the rim
    x = (b - a).normalized(); y = Vector((0., 0., 1.)).cross(x).normalized(); z = x.cross(y)
    turn = Matrix((x, y, z)).transposed().to_4x4()
    board(kit, "stirring stick", OAK, ((b - a).length - .004, .0270, .0045), Matrix.Translation((a + b) / 2.) @ turn, .0009, lv, lods, warp=3., segments=(5, 1)[lv])
    dice = random.Random("stick")
    top = lambda u, v, w=0.: Matrix.Translation((a + b) / 2.) @ turn @ Vector((u, v, .0023 + w))
    blob(kit, "compound on the stick", MUD, splash(dice, (-.052, 0.), .0128, (18, 8)[lv], 4.2, .35), top, .0024, lods)


def build_TransBucket(kit): pail(kit, "A")
def build_TransBucket__B(kit): pail(kit, "B")
def build_TransBucket__C(kit): pail(kit, "C")


# ------------------------------------------------------------ the roller tray
TL, TW, LIP, WELL = .360, .270, .065, .112


def ground(x):
    """The floor of the tray, x from the end of the well."""
    k = max(0., min(1., (x - WELL) / (TL - .020 - WELL)))
    return .0060 + (LIP - .0160) * (k if k > .06 else k * k / .12 + .03 * (k > 0.))


def rolled(x, y):
    """The floor with what the press put into the ramp: ribs across it that squeeze the roller."""
    z = ground(x)
    if WELL + .030 < x < TL - .030:
        k = (x - WELL - .030) / .0170
        side = max(0., min(1., (TW / 2. - .030 - abs(y)) / .008))
        z += .0026 * max(0., 1. - (abs(k - math.floor(k) - .5) / .24) ** 2) * side
    return z


def tray(kit, form):
    use(kit)
    data = s.dress(kit, "Kit_TransPaintTray")
    for lv, lods in LEVELS:
        dice = random.Random("tray" + form)                       # every level has the same paint on it
        # One sheet, drawn in a press: walls that lean out, round corners, a rim rolled over a wire.
        inset, corner = .014, .020
        fine = (.0017, .0060)[lv]
        xs = [inset + (WELL - inset) * k / 4. for k in range(5)]
        n = round((TL - .030 - WELL) / (.00425 if lv == 0 else .0170))
        xs += [WELL + (TL - inset - WELL) * (k + 1) / n for k in range(n)]
        ys = [-TW / 2. + inset + (TW - 2. * inset) * k / (16, 6)[lv] for k in range((16, 6)[lv] + 1)]
        arc = (6, 2)[lv]
        corners = lambda q, x, y: [(x, y, math.radians(q + 90. * k / arc)) for k in range(arc + 1)]
        low = [(x, ys[0], None) for x in xs[1:-1]] + corners(-90., xs[-1], ys[0]) + [(xs[-1], y, None) for y in ys[1:-1]] + corners(0., xs[-1], ys[-1])
        low += [(x, ys[-1], None) for x in xs[-2:0:-1]] + corners(90., xs[0], ys[-1]) + [(xs[0], y, None) for y in ys[-2:0:-1]] + corners(180., xs[0], ys[0])

        def wall(t):
            """The wall from the floor (0) to the rim (1)."""
            out, ring = inset * t ** 1.35, []
            hx, hy, r = TL / 2. - inset + out, TW / 2. - inset + out, .003 + corner * t
            for x, y, turn in low:
                if turn is not None: px, py = math.copysign(hx - r, x - TL / 2.) + r * math.cos(turn), math.copysign(hy - r, y) + r * math.sin(turn)
                elif abs(y) > ys[-1] - 1e-6: px, py = (x - TL / 2.) * (hx - r) / (TL / 2. - inset), math.copysign(hy, y)
                else: px, py = math.copysign(hx, x - TL / 2.), y * (hy - r) / ys[-1]
                g = ground(x)
                ring.append(Vector((px, py, g + (LIP - g) * (1. - (1. - t) ** 1.25 if t < 1. else 1.))))
            return ring

        def half(z, x):
            """How wide the tray is at a height."""
            h = max(0., min(1., (z - ground(x)) / (LIP - ground(x))))
            return TW / 2. - inset + inset * (1. - (1. - h) ** .8) ** 1.35 - .0001

        def shell(name, slot, up, floor, top=1., wear=True):
            mesh = bmesh.new()
            grid = [[mesh.verts.new((x - TL / 2., y, floor(x, y) + up)) for y in ys] for x in xs]
            for i in range(len(xs) - 1):
                for j in range(len(ys) - 1): mesh.faces.new((grid[i][j], grid[i + 1][j], grid[i + 1][j + 1], grid[i][j + 1]))
            rings = [wall(top * t) for t in ((.12, .35, .7, 1.) if lv == 0 else (.3, 1.))]
            last = [grid[xs.index(x)][ys.index(y)] for x, y, _ in low]
            for ring in rings:
                row = [mesh.verts.new(p) for p in ring]
                for i in range(len(row)):
                    j = (i + 1) % len(row)
                    mesh.faces.new((last[i], last[j], row[j], row[i]) if last[i] is not last[j] else (last[i], row[j], row[i]))
                last = row
            bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces[:])
            if sum(f.normal.z * f.calc_area() for f in mesh.faces) < 0.: bmesh.ops.reverse_faces(mesh, faces=mesh.faces[:])
            return kit._new_object(name, mesh, slot, "metres", "xz")

        tell(shell("pan", TIN, 0., rolled), lods, wear=False)
        wide = (1., 2.4)[lv]                                     # farther away it has fewer corners and must still go round the inside
        below = [Vector((p.x * (1. + .005 * wide), p.y * (1. + .006 * wide), p.z - .0008)) for p in wall(1.)[::2]]
        base = [Vector((p.x * (1. + .004 * wide), p.y * (1. + .005 * wide), p.z - .0010)) for p in wall(.02)[::2]]
        body = Body().rings([below, base])
        edges, mid = [body.mesh.verts.new(p) for p in base], [body.mesh.verts.new((x - TL / 2., 0., ground(x) - .0010)) for x in (.014, WELL, TL - .020)]
        for i, v in enumerate(edges):
            w = edges[(i + 1) % len(edges)]
            a, b = (min(mid, key=lambda m: abs(m.co.x - q.co.x)) for q in (v, w))
            body.mesh.faces.new((v, a, w) if a is b else (v, a, b, w))
        body.made(kit, "pan below", TIN, lods, wear=False)
        rim = wall(1.)
        thick = [p for i, p in enumerate(rim) if lv == 0 and low[i][2] is not None or i % (4, 3)[lv] == 0]
        cable(kit, "rolled rim", TIN, [Vector((p.x * 1.006, p.y * 1.008, p.z - .0004)) for p in thick + thick[:1]], .0026, (6, 4)[lv], lods)
        # Two straps under the shallow end: legs that also hook over the rung of a ladder.
        for side in (-1, 1):
            x0, y = TL / 2. - .052, side * .085
            # Their tops lie under the grooves of the ramp too.
            line = [(x0 - .012, ground(TL - .064) - .0028), (x0 + .012, ground(TL - .040) - .0028), (x0 + .020, .030), (x0 + .018, .006), (x0 + .012, .0010), (x0 - .006, .0010), (x0 - .0085, .0040)]
            strap(kit, "leg", TIN, curve([Vector((x, y, z)) for x, z in line], (3, 1)[lv]), .019, .0014, lods)
            if lv == 0:
                for dx in (-.006, .006): turned(kit, "rivet", TIN, [(.0034, 0.), (.0030, .0010), (.0016, .0015)], Matrix.Translation((x0 + dx, y, ground(TL / 2. + x0 + dx) + .0002)), 10, lods, wear=False, caps=(False, True))
        # Paint: wet in the well, rolled over the ramp, dry in layers on the walls.
        seed, level = dice.uniform(0., 40.), {"A": .0330, "B": .0150}[form]
        mesh, rows = bmesh.new(), []
        m, w = (24, 8)[lv], (16, 8)[lv]
        end = TL - .012
        for i in range(m + 1):
            first = TW / 2. - half(level, .010) - .0004     # where the deep end's wall stands at the height of the paint
            x = first + (end - first) * (i / m)
            row = []
            for j in range(w + 1):
                y = (TW / 2. - .0140) * (2. * j / w - 1.)
                wet = level + .0012 * noise.noise(Vector((x * 20., y * 9., seed)))
                film = .0016 * noise.noise(Vector((x * 13., y * 24., seed))) + .0010 * noise.noise(Vector((x * 60., y * 60., seed))) + .0013 * (1. - (x - WELL) / (end - WELL) * (1.5 if form == "B" else 1.15))
                # Where the roller left none the film goes well under, so that it ends in a line.
                film = film + .0005 if film > 0. else -.0012
                z = max(wet, rolled(x, y) + film) if x > WELL else wet
                # It climbs a little where it touches the wall.
                edge = min(x, TW / 2. - abs(y))
                z += .0022 * math.exp(-max(0., edge - .004) / .0030) * (wet >= z - .0002)
                row.append(mesh.verts.new((x - TL / 2., y * half(z, x) / (TW / 2. - .0140), min(z, LIP - .003))))
            rows.append(row)
        for a, b in zip(rows, rows[1:]):
            for j in range(w): mesh.faces.new((a[j], b[j], b[j + 1], a[j + 1]))
        tell(kit._new_object("paint", mesh, PAINT, "metres", "xz"), lods, wear=False)
        # Every job left its skin on the walls: thick at the level, ragged towards the rim.
        mesh, rows, n = bmesh.new(), [], len(low)
        for t in ((-1., 0., .30, .55, .76, .90, 1.02) if lv == 0 else (-1., 0., .6, 1.02)):
            ring = wall(max(0., min(t, 1.)))
            row = []
            for i, p in enumerate(ring):
                into = Vector((-p.x / (TL / 2.), -p.y / (TW / 2.), 0.)).normalized()
                skin = .0019 + .0034 * noise.noise(Vector((p.x * 16., p.y * 16., seed + 9.))) + .0016 * noise.noise(Vector((p.x * 60., p.y * 60., p.z * 60. + seed))) - .0046 * max(0., t - .52)
                # Its lower edge goes down into the floor of the tray.
                row.append(mesh.verts.new(p + into * max(-.0012, min(skin, .0024)) + Vector((0., 0., -.0008 if t < 0. else .0006 if t < .1 else 0.))))
            rows.append(row)
        for a, b in zip(rows, rows[1:]):
            for i in range(n):
                j = (i + 1) % n
                mesh.faces.new((a[i], b[i], b[j], a[j]))
        bmesh.ops.remove_doubles(mesh, verts=mesh.verts[:], dist=1e-5)
        tell(kit._new_object("dry paint", mesh, PAINT, "metres", "xz"), lods, wear=False)
        for k in range(9 if form == "A" else 12):
            at, size, long = dice.uniform(0., 1.), dice.uniform(.006, .020), dice.uniform(.012, .040)
            q = int(at * len(rim))
            p, o = rim[q], rim[(q + 1) % len(rim)]
            if (o - p).length < .0005: continue
            side = (o - p).normalized(); out = Vector((side.y, -side.x, 0.))
            if out.dot(Vector((p.x, p.y, 0.))) < 0.: out = -out
            deep = LIP - ground(p.x + TL / 2.)

            def spot(d, p=p, out=out, side=side, deep=deep):
                """d metres on from the crest of the rolled rim: round it first, then down the outside of the wall."""
                turn, r = math.pi / 2. - min(d, .0062) / .0028, .0028
                n = out * math.cos(turn) + Vector((0., 0., math.sin(turn)))
                at_ = p + out * .0010 + Vector((0., 0., -.0004)) + n * r
                if d <= .0062: return at_, n, side
                z = min(deep - .004, .0021 + d - .0062)
                back = inset * z / deep                          # the outside is one straight sheet from the rim to the floor
                k = min(1., (d - .0062) / .008)
                k, on = k * k * (3. - 2. * k), (at_ - p).dot(out)
                off = on + (.0016 - back - on) * k
                return p + out * off + Vector((0., 0., -z)), (out + Vector((0., 0., .25 * k))).normalized(), side
            steps = (9, 5)[lv]
            drip(kit, "run", PAINT, [spot((long + .0040) * m / steps - .0040) for m in range(steps + 1)], size * .62, .0012, lods, *(() if lv == 0 else ((-1., 0., 1.),)))
        roller(kit, form, lv, lods, dice, level)
    s.fits(kit, data)


def strap(kit, name, slot, points, width, thick, lods):
    """A bent strip of steel, its width along y."""
    mesh, rows = bmesh.new(), []
    for i, p in enumerate(points):
        d = (points[min(i + 1, len(points) - 1)] - points[max(i - 1, 0)]).normalized()
        n = Vector((-d.z, 0., d.x))
        rows.append([mesh.verts.new(p + n * a + Vector((0., b, 0.))) for a, b in ((-thick / 2., -width / 2.), (thick / 2., -width / 2.), (thick / 2., width / 2.), (-thick / 2., width / 2.))])
    for a, b in zip(rows, rows[1:]):
        for i in range(4): mesh.faces.new((a[i], a[(i + 1) % 4], b[(i + 1) % 4], b[i]))
    mesh.faces.new(rows[0][::-1]); mesh.faces.new(rows[-1])
    bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces[:])
    return tell(kit._new_object(name, mesh, slot, "metres", "xz"), lods, wear=False)


def roller(kit, form, lv, lods, dice, level):
    """A nine inch cover on a wire cage: the nap clotted with paint, the tube's end showing, a handle with a thread for a pole."""
    wire, black = "Prop_Aluminium", worn("Prop_PlasticBlack")
    x, skew = .215 - TL / 2., (4., -7.)[form == "B"]
    r0 = .0285
    z = rolled(.215, 0.) + r0 + .0012
    turn = Matrix.Translation((x, -.004, z)) @ Matrix.Rotation(math.radians(skew), 4, "Z") @ Matrix.Rotation(-math.pi / 2., 4, "X")      # its axis is y
    seed = random.Random("nap" + form).uniform(0., 60.)
    sides, rings, half = (34, 14)[lv], (26, 8)[lv], .1135
    mesh, rows = bmesh.new(), []
    for j in range(rings + 1):
        v = half * (2. * j / rings - 1.)
        t = min(1., (half - abs(v)) / .007)
        row = []
        for k in range(sides):
            a = 2. * math.pi * k / sides
            c, n = math.cos(a), math.sin(a)
            r = r0 - .0060 * (1. - math.sqrt(max(0., 1. - (1. - t) ** 2)))
            clot = noise.noise(Vector((c * 2.3, n * 2.3, v * 30. + seed)))
            if lv == 0: r += .0011 * noise.noise(Vector((c * 9., n * 9., v * 260. + seed))) + .0009 * clot
            # It rests on the ribs and is pressed flat there.
            down = -(turn.to_3x3() @ Vector((c, n, 0.))).z
            r = min(r, (r0 - .0012) / max(down, .2)) if down > .8 else r
            row.append(mesh.verts.new(turn @ Vector((r * c, r * n, v))))
        rows.append(row)
    for a, b in zip(rows, rows[1:]):
        for k in range(sides): mesh.faces.new((a[k], a[(k + 1) % sides], b[(k + 1) % sides], b[k]))
    tell(kit._new_object("nap", mesh, NAP, "metres", "xz"), lods, wear=False)
    for side in (-1., 1.):
        end = turn @ Matrix.Translation((0., 0., side * (half - .0005))) @ Matrix.Rotation(0. if side > 0 else math.pi, 4, "X")
        turned(kit, "tube", CARD, [(.0230, -.004), (.0228, .0002), (.0205, .0002), (.0203, -.008)], end, sides, lods, wear=False, caps=(False, False))
        turned(kit, "end cap", "Prop_PlasticBlack", [(.0204, -.006), (.0204, -.0012), (.0192, .0004), (.0165, .0006), (.0150, -.0012), (.0085, -.0012), (.0075, .0030), (.0060, .0042), (.0001, .0042)] if lv == 0 else [(.0204, -.006), (.0192, .0004), (.0001, .0010)], end, (18, 8)[lv], lods, caps=(False, False))
    # The wire: out of one end, round the cover, up to the handle over the shallow end.
    a = turn @ Vector((0., 0., half))
    spine = [a + Vector((0., -.004, 0.)), a + Vector((0., .010, 0.)), a + Vector((.006, .0165, .0025)), a + Vector((.034, .0170, .0140)), a + Vector((.066, .0120, .0270)), a + Vector((.086, -.030, .0360)), a + Vector((.102, -.085, .0440)), a + Vector((.116, -.105, .0505)), a + Vector((.150, -.112, .0640))]
    if form == "B": spine = [Vector((p.x, p.y, p.z - .006 * max(0., i - 2))) for i, p in enumerate(spine)]
    cable(kit, "frame", wire, curve(spine, (4, 1)[lv]), .0032, (8, 4)[lv], lods)
    axis = (spine[-1] - spine[-2]).normalized()
    z_ = axis; x_ = z_.cross(Vector((0., 0., 1.))).normalized(); y_ = z_.cross(x_)
    place = Matrix.Translation(spine[-1] - axis * .012) @ Matrix((x_, y_, z_)).transposed().to_4x4()
    line = [(.0036, 0.), (.0100, 0.), (.0118, .0016), (.0118, .0100), (.0098, .0130)]
    if lv == 0:
        for k in range(6): line += [(.0112, .0210 + .0125 * k), (.0124, .0232 + .0125 * k), (.0124, .0278 + .0125 * k), (.0112, .0300 + .0125 * k)]
    line += [(.0126, .1020), (.0134, .1080), (.0134, .1160), (.0122, .1180), (.0098, .1180), (.0090, .1150), (.0088, .0980)]
    turned(kit, "handle", "Prop_PlasticBlack", line, place, (16, 8)[lv], lods, kind=TOUCHED, caps=(False, True))


def build_TransPaintTray(kit): tray(kit, "A")
def build_TransPaintTray__B(kit): tray(kit, "B")


# ------------------------------------------------------------ the carton of carpet tiles
SIDE, HIGH, WALL = .625, .200, .0042


def corrugated(kit, name, place, width, height, lv, lods, waves=True, curl=0., number=None, belly=0.):
    """Two liners with a flute between them. place(u, v, out): u along the crease, v away from it. The flutes show on the far edge."""
    nu, nv = ((10, 6), (3, 2))[lv]
    lift = lambda u, v: curl * (v / height) ** 2 * (1. + .5 * u / width) + belly * (1. - (2. * u / width) ** 2) * math.sin(math.pi * v / height)
    for out, flip in ((WALL / 2., False), (-WALL / 2., True)):
        mesh = bmesh.new()
        rows = [[mesh.verts.new(place(width * (i / nu - .5), height * j / nv, out + lift(width * (i / nu - .5), height * j / nv))) for i in range(nu + 1)] for j in range(nv + 1)]
        for a, b in zip(rows, rows[1:]):
            for i in range(nu): mesh.faces.new((a[i], a[i + 1], b[i + 1], b[i])[::-1 if flip else 1])
        tell(kit._new_object(name, mesh, CARD, "metres", "xz"), lods, number=number, wear=False)
    # The cut edges: across the flutes one sees the wave, along them a torn strip that lies deeper.
    far = lambda u, out: place(u, height, out + lift(u, height))
    if lv == 0 and waves:
        mesh, step = bmesh.new(), .0073
        count = int(width / step)
        for k in range(count):
            for a, b, za, zb in ((0., .25, -1., -.1), (.25, .5, -.1, 1.), (.5, .75, 1., .1), (.75, 1., .1, -1.)):
                u0, u1 = -width / 2. + step * (k + a), -width / 2. + step * (k + b)
                o0, o1 = za * (WALL / 2. - .0009), zb * (WALL / 2. - .0009)
                mesh.faces.new([mesh.verts.new(p) for p in (far(u0, o0 - .0003), far(u1, o1 - .0003), far(u1, o1 + .0003), far(u0, o0 + .0003))])
        bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces[:])
        normal = place(0., height + .01, 0.) - place(0., height, 0.)
        for f in mesh.faces:
            f.normal_update()
            if f.normal.dot(normal) < 0.: f.normal_flip()
        tell(kit._new_object(name + " flute", mesh, CARD, "metres", "xz"), lods, number=number, wear=False)
        for out in (-WALL / 2., WALL / 2.):
            o = math.copysign(WALL / 2. - .0005, out)
            mesh = bmesh.new()
            row = [[mesh.verts.new(far(width * (i / nu - .5), q)) for q in (out, o)] for i in range(nu + 1)]
            for a, b in zip(row, row[1:]):
                f = mesh.faces.new((a[0], b[0], b[1], a[1])); f.normal_update()
                if f.normal.dot(normal) < 0.: f.normal_flip()
            tell(kit._new_object(name + " liner", mesh, CARD, "metres", "xz"), lods, number=number, wear=False)
        deep = .0045
    else: deep = .0004
    mesh = bmesh.new()
    row = [[mesh.verts.new(place(u_, height - deep, q + lift(u_, height - deep))) for q in (-WALL / 2., WALL / 2.)] for u_ in (width * (i / nu - .5) for i in range(nu + 1))]
    normal = place(0., height + .01, 0.) - place(0., height, 0.)
    for a, b in zip(row, row[1:]):
        f = mesh.faces.new((a[0], b[0], b[1], a[1])); f.normal_update()
        if f.normal.dot(normal) < 0.: f.normal_flip()
    for side in (-1, 1):
        u = side * width / 2.
        normal2 = place(u + side * .01, 0., 0.) - place(u, 0., 0.)
        col = [[mesh.verts.new(place(u, height * j / nv, q + lift(u, height * j / nv))) for q in (-WALL / 2., WALL / 2.)] for j in range(nv + 1)]
        for a, b in zip(col, col[1:]):
            f = mesh.faces.new((a[0], b[0], b[1], a[1])); f.normal_update()
            if f.normal.dot(normal2) < 0.: f.normal_flip()
    tell(kit._new_object(name + " edge", mesh, CARD, "metres", "xz"), lods, number=number, wear=False)


def tiles(kit, form):
    use(kit)
    data = s.dress(kit, "Kit_TransTileBox")
    dice = random.Random("tiles" + form)
    planes = (s.front(-SIDE / 2. + WALL / 2.), s.right(SIDE / 2. - WALL / 2.), s.back(SIDE / 2. - WALL / 2.), s.left(-SIDE / 2. + WALL / 2.))
    bend = {"A": (122.5, 27., .3, 21.), "B": (126., 29., .1, 14.)}[form]
    for lv, lods in LEVELS:
        dice = random.Random("tiles" + form)
        for k, plane in enumerate(planes):
            corrugated(kit, "wall", lambda u, v, o=0., plane=plane: plane(u, v, o), SIDE - (2. * WALL - .0012 if k % 2 else .0002), HIGH, lv, lods, waves=False, belly=.0032, number=own("wall", k))
            # A flap turns out at its crease: a round fold, not a hinge.
            a = math.radians(bend[k])
            hinge = plane(0., HIGH, 0.)
            across, out = plane(1., 0., 0.) - plane(0., 0., 0.), plane(0., 0., 1.) - plane(0., 0., 0.)
            up = Vector((0., 0., 1.))
            width, r = SIDE - (.008 if k % 2 == 0 else .016), .0065
            long = SIDE / 2. - .004

            def flap(u, v, o=0., a=a, hinge=hinge, across=across, out=out):
                bent = min(v / r, a) if a > .02 else 0.
                if v < r * a and a > .02:
                    c = out * (r * (1. - math.cos(bent))) + up * (r * math.sin(bent))
                    d = out * math.sin(bent) + up * math.cos(bent)
                else:
                    c = out * (r * (1. - math.cos(a))) + up * (r * math.sin(a)) + (out * math.sin(a) + up * math.cos(a)) * (v - r * a if a > .02 else v)
                    d = out * math.sin(a) + up * math.cos(a)
                n = out * math.cos(a if v >= r * a else bent) - up * math.sin(a if v >= r * a else bent)
                return hinge + across * u + c + n * o
            fold(kit, flap, width, r * a, lv, lods, own("flap", k))
            corrugated(kit, "flap", lambda u, v, o=0., flap=flap, a=a: flap(u, v + r * a, o), width, long - r * a, lv, lods, curl=(-.010, .008, -.006, .012)[k], number=own("flap", k))
        bottom = Body().fill(rounded(SIDE - .002, SIDE - .002, .002, 1), [], lambda u, v, w=0.: Vector((u, v, .0006 + w)), 0.)
        bottom.made(kit, "bottom", CARD, lods, wear=False)
        # The tiles: a dark hard back, a level loop pile; nobody squared them up.
        count, thick = {"A": 16, "B": 13}[form], .0072
        size = SIDE - 2. * WALL - .010
        z = .003
        for k in range(count):
            last = k >= count - 3
            turn = 0. if k < count - 1 else {"A": 2.1, "B": -1.6}[form]
            span = size if k < count - 1 else .590
            at = (dice.uniform(-.0022, .0022), dice.uniform(-.0022, .0022)) if k < count - 1 else ({"A": (.004, -.004), "B": (-.006, .003)}[form])
            lift = 0. if k < count - 1 else .010
            if lv and not last:
                z += thick; continue
            tile(kit, span, at, z + lift, turn + dice.uniform(-.25, .25), lift, lv, lods, k, last)
            z += thick + (.0002 if not last else .0006)
        top = z + .010
        roll(kit, (.120, .095) if form == "A" else (-.130, -.060), top + .0012, lv, lods, dice, form)
        words(kit, planes, lv, lods)
        if form == "B":
            # A broken one leans in the corner of the box.
            a = math.radians(72.)
            place = Matrix.Translation((.040, .214, top + .006)) @ Matrix.Rotation(math.radians(-2.), 4, "Z") @ Matrix.Rotation(a, 4, "X")
            shape = [(-.19, 0.), (.18, 0.), (.185, .115), (.120, .128), (.070, .121), (.010, .150), (-.060, .146), (-.110, .171), (-.188, .176)]
            for name, slot, o0, o1 in (("piece pile", TILE, .0027, .0068), ("piece back", "Prop_Rubber", 0., .0027)):
                body = Body()
                plane = lambda u, v, w=0.: place @ Vector((u, v, w))
                body.rings([[plane(u, v, o1) for u, v in shape], [plane(u, v, o0) for u, v in shape]]).fill(shape, [], plane, o1).fill(shape, [], lambda u, v, w=0.: plane(u, v, -w), -o0)
                bmesh.ops.remove_doubles(body.mesh, verts=body.mesh.verts[:], dist=3e-5)      # closed first: of loose sheets nobody knows which side is outside
                bmesh.ops.recalc_face_normals(body.mesh, faces=body.mesh.faces[:])
                for v in body.mesh.verts: v.co = place.inverted() @ v.co
                tell(mapped(kit, name, body.mesh, slot, (0., .10), 0.), lods, wear=False).matrix_world = place
    s.fits(kit, data)


def fold(kit, place, width, long, lv, lods, number):
    """The crease, where the board is crushed thin."""
    steps, n = (5, 2)[lv], (10, 3)[lv]
    for out, flip in ((WALL / 2., False), (-WALL / 2., True)):
        mesh = bmesh.new()
        rows = []
        for j in range(steps + 1):
            t = j / steps
            pinch = 1. - .55 * math.sin(math.pi * t)
            rows.append([mesh.verts.new(place(width * (i / n - .5), long * t, out * pinch)) for i in range(n + 1)])
        for a, b in zip(rows, rows[1:]):
            for i in range(n): mesh.faces.new((a[i], a[i + 1], b[i + 1], b[i])[::-1 if flip else 1])
        tell(kit._new_object("crease", mesh, CARD, "metres", "xz"), lods, number=number, wear=False)


def mapped(kit, name, mesh, slot, at, turn):
    """The pile's picture shows joints every .6 metres; one tile lies between two of them."""
    uv = mesh.loops.layers.uv.new("UVMap")
    c, n = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    for face in mesh.faces:
        for loop in face.loops:
            x, y = loop.vert.co.x - at[0], loop.vert.co.y - at[1]
            loop[uv].uv = (.30 + .93 * (x * c + y * n), .30 + .93 * (y * c - x * n))
    return kit._new_object(name, mesh, slot, "keep", "xz")


def tile(kit, size, at, z, turn, lift, lv, lods, number, near):
    """One carpet tile: a back of hard rubber and the pile on it; a loose one is not flat."""
    c, n_ = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    nu = (8 if lift else 1, 3 if lift else 1)[lv]
    sag = (lambda u, v: -lift * .88 * max(0., 1. - ((2. * u / size) ** 4 + (2. * v / size) ** 4) * .5) + .004 * noise.noise(Vector((u * 5., v * 5., 3.)))) if lift else (lambda u, v: 0.)
    for name, slot, z0, z1, less in (("back", "Prop_Rubber", 0., .0026, 0.), ("pile", TILE, .0026, .0068, .0006)):
        h = size / 2. - less
        place = lambda u, v, w: Vector((at[0] + u * c - v * n_, at[1] + u * n_ + v * c, z + w + sag(u, v)))
        mesh = bmesh.new()
        rows = [[mesh.verts.new(place(h * (2. * i / nu - 1.), h * (2. * j / nu - 1.), z1)) for i in range(nu + 1)] for j in range(nu + 1)]
        if near and name == "pile" or lift and name == "back":
            for a, b in zip(rows, rows[1:]):
                for i in range(nu): mesh.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
        edge = [(i, 0) for i in range(nu)] + [(nu, j) for j in range(nu)] + [(i, nu) for i in range(nu, 0, -1)] + [(0, j) for j in range(nu, 0, -1)]
        up = [rows[j][i] for i, j in edge]
        down = [mesh.verts.new(place(h * (2. * i / nu - 1.), h * (2. * j / nu - 1.), z0)) for i, j in edge]
        for i in range(len(edge)): mesh.faces.new((down[i], down[(i + 1) % len(edge)], up[(i + 1) % len(edge)], up[i]))
        tell(mapped(kit, "tile " + name, mesh, slot, at, turn), lods, number=own("tile", number), wear=False)


def roll(kit, at, z, lv, lods, dice, form):
    """A roll of masking tape: its windings slid a little, the end hangs loose."""
    sides = (48, 16)[lv]
    line = [(.0385, 0.), (.0385, .0480)]
    step = (9, 2)[lv]
    for k in range(step + 1):
        r = .0385 + .0150 * k / step
        line.append((r, .0480 + (dice.uniform(-.0003, .0005) if 0 < k < step else 0.)))
    line += [(.0535, 0.)]
    turned(kit, "tape", TAPE, line[::-1], Matrix.Translation((*at, z)), sides, lods, wear=False, caps=(False, False))
    turned(kit, "core", CARD, [(.0384, .0478), (.0362, .0478), (.0362, .0002)], Matrix.Translation((*at, z)), sides, lods, wear=False, caps=(False, False))
    mesh, rows, n = bmesh.new(), [], (9, 3)[lv]
    a0 = -2.2 if form == "A" else .6
    for k in range(n + 1):
        t = k / n
        a, r = a0 + .62 * t, .0537 + .0100 * t ** 2
        rows.append([mesh.verts.new((at[0] + r * math.cos(a), at[1] + r * math.sin(a), z + v + (.0020 * math.sin(k * 2.1 + i * 5.) if k == n else 0.) * (i == 1))) for i, v in enumerate((.0006, .024, .0474))])
    for a, b in zip(rows, rows[1:]):
        for i in range(2):
            mesh.faces.new((a[i], b[i], b[i + 1], a[i + 1]))
            mesh.faces.new([mesh.verts.new(v.co - Vector((0., 0., 0.)) + (Vector((at[0], at[1], v.co.z)) - v.co).normalized() * .0002) for v in (a[i], a[i + 1], b[i + 1], b[i])])
    tell(kit._new_object("loose end", mesh, TAPE, "metres", "xz"), lods, wear=False)


def words(kit, planes, lv, lods):
    """What a carpet mill printed on its cartons."""
    more = dict(lods=lods, resolution=1)
    for k in (1, 3):
        face = lambda u, v, w=0., plane=planes[k]: plane(u, v, WALL / 2. + .0032 * (1. - (2. * u / SIDE) ** 2) * math.sin(math.pi * min(1., max(0., v / HIGH))) + w)
        s.letters(kit, "print", "MODULAR CARPET TILE", .046, face, INK, at=(0., .128), out=.0006, **more)
        if lv == 0:
            s.letters(kit, "print", "16 TILES   24 IN x 24 IN", .024, face, INK, at=(-.100, .078), out=.0006, **more)
            s.letters(kit, "print", "STORE FLAT   KEEP DRY", .017, face, INK, at=(-.100, .046), out=.0006, **more)


def build_TransTileBox(kit): tiles(kit, "A")
def build_TransTileBox__B(kit): tiles(kit, "B")
