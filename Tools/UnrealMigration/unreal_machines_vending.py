"""The snack machine for the Unreal build only, built like the glass fronts of about 1988 to 1994: one steel door with a window, a column of
plates for the money and a flap to push; behind the glass five shelves of sheet steel, a wire spiral in every lane, bags and bars in them,
a card with a number and a price before each lane, and a fluorescent tube over it all.

Size, collision, stands, anchors and the places of window, keypad and flap stay Unity's (assets/vending_machine.py). Three forms: what is
sold out, an older tube, a note and a sticker. The light of the tube is in the picture (unreal_machines_prints.py).
"""
import math
import random

from mathutils import Matrix, Vector

import unreal_shapes as s
from unreal_computers import paper
from unreal_machines import Print, cap, foot, louvres, moulding, screw, spring, stands
from unreal_machines_prints import GOODS, KEYS, KINDS, at
from unreal_shapes import Body, block, circle, hole, opening, rounded, tell
from unreal_wear import NOTE, TAG, TOUCHED, VENT, own, use, worn

MODELS = {"vending_machine": ("Kit_VendingMachine", "ABC")}
SMOOTH_ANGLE, REFINE = 34., False
ART = "Prop_VendingFront"
W, H, FLOOR = .900, 1.830, .050
FACE, DOOR, BACK = -.412, -.284, .420                       # the door's sheet, its rear edge, the back of the cabinet
GLASS = (.620, 1.135, -.100, 1.1325)                        # width, height, middle
FLAP = (.560, .195, -.100, .3675)
COLUMN = .325
SHELVES = (1.508, 1.303, 1.118, .945, .772)
FRONT, REAR, INNER = -.290, .125, (-.432, .232)             # of the shelves, and the inside's width
# What is gone: (shelf, lane): how many are left (0, or 1: only the one in front).
GONE = {"A": {(0, 3): 0, (2, 1): 0, (3, 2): 0, (3, 5): 1, (4, 6): 0, (1, 4): 1},
        "B": {(0, 0): 1, (1, 1): 0, (1, 2): 0, (2, 3): 1, (3, 0): 0, (4, 1): 0, (4, 2): 0, (4, 7): 1},
        "C": {(0, 1): 0, (0, 4): 1, (1, 0): 0, (1, 3): 0, (2, 0): 0, (2, 2): 0, (2, 4): 1, (3, 1): 0, (3, 4): 0, (3, 6): 0, (3, 7): 1, (4, 0): 1, (4, 3): 0, (4, 5): 0}}


def wrapper(print_, cell, kind, size, place, nu, nv, back):
    """A filled wrapper: a cushion between two flat seals. place(u, v, out) in metres from the middle of its lower edge."""
    w, h = size
    deep = {"bag": .021, "pack": .017, "bar": .0095, "roll": .0125}[kind]
    seal = .052 if kind != "roll" else .036

    def side(sign):
        def point(u, v):
            a, b = 2. * u - 1., 2. * v - 1.
            # Columns gather at the edges, where the film turns; the first and last rows are the seals.
            a = math.copysign(1. - (1. - abs(a)) ** 1.5, a)
            b = min(1., abs(b) / (1. - 2. * seal))
            z = deep * max(0., 1. - abs(a) ** (2.4 if kind != "bar" else 5.)) ** .6 * max(0., 1. - b ** (2.8 if kind in ("bag", "pack") else 7.)) ** .62
            pinch = 1. - (.055 if kind == "bag" else .03) * max(0., 1. - b ** 2.)
            return place(sign * a * w / 2. * pinch, v * h, sign * z)
        return point
    u_at = lambda u: .5 + .5 * math.copysign(1. - (1. - abs(2. * u - 1.)) ** 1.5, 2. * u - 1.)
    for sign, cols, rows in ((1, nu, nv),) + (((-1, max(2, nu // 2), max(3, nv // 2)),) if back else ()):
        point = side(sign)
        ups = [0.] + [seal + (1. - 2. * seal) * k / (rows - 2) for k in range(rows - 1)] + [1.]
        line = [[(print_.mesh.verts.new(point(i / cols, v)), print_.at(cell, u_at(i / cols), v)) for i in range(cols + 1)] for v in ups]
        for a, b in zip(line, line[1:]):
            for i in range(cols): print_.face([a[i], a[i + 1], b[i + 1], b[i]])


def stock(kit, form, lv, lods):
    """The shelves and what is on them."""
    K = worn("Prop_PlasticBlack")
    dice = random.Random("stock " + form)
    inside, goods, wire = Print(at), Print(at), Print(at)
    x0, x1 = INNER
    for row, z in enumerate(SHELVES):
        lanes, kind = len(GOODS[row]), KINDS[row]
        pitch = (x1 - x0 - .008) / lanes
        # The sheet, its folded front with the rail for the cards, and a wall between every two lanes.
        inside.grid("floor", lambda u, v: Vector((x0 + (x1 - x0) * v, FRONT + .002 + (REAR - FRONT) * u, z))[:] if False else Vector((x1 - (x1 - x0) * v, FRONT + .002 + (REAR - FRONT - .004) * u, z)), 1, 1)
        inside.grid("lip", lambda u, v: Vector((x0 + (x1 - x0) * u, FRONT + (.006 if v < .5 else 0.), z - .030 + .034 * v)), 1, 1)
        if lv == 0:
            rail = s.front(FRONT + .003, (x0 + x1) / 2., z - .013)
            for v, t in ((.0108, .0046), (-.0108, .0052)): block(kit, "card rail", K, rail, (x1 - x0 - .002, .0030, t), .0008, .0006, 2, lods, (0., v))
        for lane in range(lanes + 1):
            x = x0 + .004 + pitch * lane
            high = (.070, .070, .060, .048, .046)[row]
            line = [(0., -.002), (.016, high * .42), (.075, high), (REAR - FRONT - .006, high)] if lv == 0 else [(0., 0.), (.05, high), (REAR - FRONT - .006, high)]
            for (a, ha), (b, hb) in zip(line, line[1:]):
                far = REAR - FRONT
                for side in (1, -1):
                    quad = [(Vector((x + side * .0006, FRONT + a, z)), (a, 0)), (Vector((x + side * .0006, FRONT + b, z)), (b, 0)), (Vector((x + side * .0006, FRONT + b, z + hb)), (b, 1)), (Vector((x + side * .0006, FRONT + a, z + ha)), (a, 1))]
                    inside.face([(inside.mesh.verts.new(p), at("floor", q / far, .15 + .6 * h)) for p, (q, h) in quad][::side])
        for lane in range(lanes):
            x = x0 + .004 + pitch * (lane + .5)
            left = GONE[form].get((row, lane), 3)
            r = (.0405, .0405, .0380, .0290, .0270)[row]
            step = (.046, .046, .040, .027, .029)[row]
            tilt = dice.uniform(-1., 1.)
            # The card before the lane.
            inside.flat(("tag", row, lane), s.front(FRONT + .003, x, z - .013), (.0560 if lanes < 6 else .0520, .0168 if lanes < 6 else .0156), (dice.uniform(-.003, .003), 0.), .0006, dice.uniform(-.8, .8))
            # The spiral: it ends low in front. Behind goods only the first turns can be seen.
            start = FRONT + .008
            turns = (2.5 if left else 8.5 if step > .035 else 11.5) if lv == 0 else (1.25 if left else 3.25)
            spring(wire, "wire", lambda t, u, v: Vector((x + u, start + t, z + r + .0035 + v)), r, step if lv == 0 or left else step * 2., turns, (16, 9)[lv] if left else (13, 8)[lv], 4 if left and lv == 0 else 3, .0019 if r > .03 else .0016, -90. + 14. * tilt, 1 if lane % 2 else -1, REAR - FRONT)
            size = {"bag": (.1160, .1500), "pack": (.1120, .1131), "bar": (.0680, .1115), "roll": (.0630, .1033)}[kind]
            for n in range(min(left, (3, 2)[lv])):
                lean, roll, twist = math.radians(dice.uniform(2., 9.)), math.radians(dice.gauss(0., 2.6)), math.radians(dice.gauss(0., 5.))
                turn = Matrix.Rotation(twist, 3, "Z") @ Matrix.Rotation(-lean, 3, "X") @ Matrix.Rotation(roll, 3, "Y")
                base = Vector((x + dice.gauss(0., .002), start + step * (n + .66), z + .003 + (.0015 if n else 0.)))
                grid = ((8, 11), (4, 6), (3, 5))[n] if lv == 0 and kind in ("bag", "pack") else ((6, 8), (4, 5), (2, 4))[n] if lv == 0 else ((4, 5), (2, 3))[n]
                wrapper(goods, ("front" if n == 0 else "behind", row, lane), kind, size, lambda a, b, o: base + turn @ Vector((a, -o, b)), *grid, back=False)
    # The cabinet's inside: two walls, the rear, the ceiling, and the pan that everything drops into.
    z0, z1 = .545, 1.728
    inside.grid("side", lambda u, v: Vector((x0, DOOR + .004 + (REAR - DOOR - .004) * u, z0 + (z1 - z0) * v)), 2, 4)
    inside.grid("side", lambda u, v: Vector((x1, REAR - (REAR - DOOR - .004) * u, z0 + (z1 - z0) * v)), 2, 4, (1., 0., 0., 1.))
    inside.grid("rear", lambda u, v: Vector((x0 + (x1 - x0) * u, REAR, z0 + (z1 - z0) * v)), 1, 2)
    inside.grid("ceiling", lambda u, v: Vector((x0 + (x1 - x0) * v, DOOR + .004 + (REAR - DOOR - .004) * u, z1)), 4, 1)
    inside.grid("chute", lambda u, v: Vector((x0 + (x1 - x0) * u, DOOR - .004 + .22 * v ** 2., z0 + .004 + .085 * v)), 1, 3)
    # The tube, in two sockets under a white reflector.
    length, tz, ty = .560, 1.673, -.338
    sides = (14, 7)[lv]
    cell = "tube old" if form == "C" else "tube"
    inside.grid(cell, lambda u, v: Vector((GLASS[2] + length * (v - .5), ty + .0128 * math.cos(2. * math.pi * u), tz + .0128 * math.sin(2. * math.pi * u))), sides, 6 if lv == 0 else 3)
    inside.made(kit, "shelves", ART, lods)
    wire.made(kit, "spirals", ART, lods)
    goods.made(kit, "goods", ART, lods)
    for end in (-1, 1):
        cap_ = (s.left if end < 0 else s.right)(GLASS[2] + end * length / 2. - end * .004, ty, tz)
        ring = lambda r, o: [cap_(u, v, o) for u, v in circle(r, sides)]
        Body().rings([ring(.0115, .012), ring(.0134, .011), ring(.0134, 0.)], close=False).fill(circle(.0115, sides), [], cap_, .012).made(kit, "tube cap", "Prop_Aluminium", lods, wear=False)
        block(kit, "tube socket", worn("Prop_PlasticWhite"), cap_, (.030, .042, .014), .004, .001, max(1, lv), lods, (0., .006), .008)


def door(kit, form, lv, lods):
    STEEL, K, P = worn("Prop_SteelBlack"), worn("Prop_PlasticBlack"), worn("Prop_PlasticWhite")
    n = (5, 2)[lv]
    zc, tall = (H + FLOOR) / 2., H - FLOOR
    face = s.front(FACE, 0., zc)
    up = lambda z: z - zc
    outline = lambda inset: rounded(W - 2. * inset, tall - 2. * inset, max(.0075 - inset, 1e-4), n)
    sheet = Body()
    sheet.rings(s.bevel(face, outline, .0045, (3, 1)[lv]) + [[s.front(DOOR, 0., zc)(u, v) for u, v in outline(0.)], [s.front(DOOR, 0., zc)(u, v) for u, v in outline(.022)]])
    window = hole(GLASS[0], GLASS[1], .010, n, (GLASS[2], up(GLASS[3])))
    flap = hole(FLAP[0], FLAP[1], .008, n, (FLAP[2], up(FLAP[3])))
    bay = hole(.1540, 1.0300, .006, n, (COLUMN, up(1.1700)))
    holes = [opening(kit, "window", sheet, face, window, .0160, lv, .0010, None, lods), opening(kit, "flap bay", sheet, face, flap, .1000, lv, .0010, None, lods),
             opening(kit, "column floor", sheet, face, bay, .0060, lv, .0008, K, lods)]
    sheet.fill(lambda d: outline(.0045 + d), holes, face)
    sheet.made(kit, "door sheet", STEEL, lods)

    # Window: an aluminium frame, a rubber lip, the glass, and the door's own depth behind it, lit by the tube.
    line = hole(GLASS[0], GLASS[1], .010, n, (GLASS[2], up(GLASS[3])))
    moulding(kit, "window frame", "Prop_Aluminium", face, line, [(.0190, .0002), (.0190, .0042), (.0178, .0056), (.0066, .0056), (.0054, .0046), (.0054, .0030), (.0006, .0026), (-.0006, .0014), (-.0006, -.0100)] if lv == 0 else
             [(.0190, .0002), (.0186, .0054), (.0006, .0050), (-.0006, -.0100)], lods, wear=False)
    moulding(kit, "window rubber", "Prop_Rubber", face, line, [(-.0004, -.0088), (-.0060, -.0100), (-.0072, -.0116), (-.0072, -.0150)] if lv == 0 else [(-.0004, -.0090), (-.0070, -.0110), (-.0072, -.0150)], lods, wear=False)
    kit.quad(GLASS[0] + .002, GLASS[1] + .002, (GLASS[2], FACE + .0140, GLASS[3]), "Prop_Glass", facing="-y", uv="metres", name="window glass")
    tell(kit.parts[-1], lods, wear=False)
    reveal = Print(at)
    gx0, gx1, gz0, gz1 = GLASS[2] - GLASS[0] / 2., GLASS[2] + GLASS[0] / 2., GLASS[3] - GLASS[1] / 2., GLASS[3] + GLASS[1] / 2.
    y0, y1 = FACE + .0155, DOOR + .002
    reveal.grid("reveal", lambda u, v: Vector((gx0, y0 + (y1 - y0) * u, gz0 + (gz1 - gz0) * v)), 1, 2)
    reveal.grid("reveal", lambda u, v: Vector((gx1, y1 - (y1 - y0) * u, gz0 + (gz1 - gz0) * v)), 1, 2, (1., 0., 0., 1.))
    reveal.grid("reveal", lambda u, v: Vector((gx0 + (gx1 - gx0) * u, y0 + (y1 - y0) * v, gz0)), 1, 1, (.1, .02, .1, .10))
    reveal.grid("ceiling", lambda u, v: Vector((gx0 + (gx1 - gx0) * v, y0 + (y1 - y0) * u, gz1)), 1, 1)
    reveal.made(kit, "window depth", ART, lods)

    # Aluminium at both edges, and the header between them.
    for x in (-.4385, .4385): block(kit, "door trim", "Prop_Aluminium", face, (.0150, tall - .024, .0066), .0030, .0016, lv, lods, (x, 0.), 0.)
    block(kit, "header", K, face, (.8540, .0780, .0044), .0040, .0016, lv, lods, (0., up(1.7720)), 0.)
    art = Print(at)
    on = lambda depth, x=0., z=0.: s.front(FACE - depth, x, z)
    if form != "B" and lv == 0: art.flat("header", on(.0044, 0., 1.7720), (.1870, .0340))
    for z in ((1.7330, 1.8110) if lv == 0 else ()): block(kit, "header strip", "Prop_Aluminium", face, (.8540, .0050, .0060), .0010, .0010, 1, lods, (0., up(z)))

    # The flap: a bay in the door, a plate that swings on a rod, a lip to push.
    fx, fz = FLAP[2], FLAP[3]
    moulding(kit, "flap frame", K, face, hole(FLAP[0], FLAP[1], .008, n, (fx, up(fz))), [(.0180, .0002), (.0174, .0050), (.0160, .0062), (.0030, .0062), (.0004, .0046), (-.0008, .0010), (-.0008, -.0200)] if lv == 0 else [(.0180, .0002), (.0170, .0060), (.0010, .0060), (-.0008, -.0200)], lods)
    inner = s.front(DOOR - .004, fx, fz)
    Body().fill(rounded(FLAP[0], FLAP[1], .004, 1), [], inner).made(kit, "flap dark", K, lods, wear=False)
    lean = math.radians({"A": 2.5, "B": 4.5, "C": 2.0}[form])
    hinge = Vector((fx, FACE + .0150, fz + FLAP[1] / 2. - .012))
    swing = lambda u, v, o=0.: hinge + Vector((u, -o * math.cos(lean) + v * math.sin(lean) * -1. * -1., v * math.cos(lean) + o * math.sin(lean)))
    plate = lambda u, v, o=0.: swing(u, v - .0800, o)
    block(kit, "flap", K, plate, (FLAP[0] - .012, .1640, .0060), .0050, .0014, lv, lods, (0., 0.), 0., .004, kind=TOUCHED)
    if lv == 0:
        block(kit, "flap lip", K, plate, (FLAP[0] - .060, .0200, .0100), .0050, .0024, 0, lods, (0., -.0600), .0060, kind=TOUCHED)
        for v in (.030, .038, .046, .054): block(kit, "flap rib", K, plate, (FLAP[0] - .060, .0026, .0012), .0010, .0006, 2, lods, (0., v), .0060)
        s.cable(kit, "flap rod", "Prop_Chrome", [hinge + Vector((x, -.002, .003)) for x in (-FLAP[0] / 2., FLAP[0] / 2.)], .0035, 8, lods)
    art.flat("push", plate, (.1500, .0282), (0., -.0150), .0063)

    # Kick plate: pressed ribs over the whole width.
    block(kit, "kick plate", STEEL, face, (.8540, .1700, .0022), .0040, .0012, lv, lods, (0., up(.1530)))
    for k in range(7 if lv == 0 else 0): block(kit, "kick rib", STEEL, face, (.8300, .0085, .0046), .0040, .0024, 1, lods, (0., up(.0855 + .0225 * k)), .0018)
    if lv == 0:
        for x in (-.4150, .4150):
            for z in (.0760, .2300): screw(kit, on(.0022), (x, z), .0040, lods, turn=x * 9. + z * 7.)

    # The column: plates of black plastic in a shallow bay, each with its own job.
    deep = -.0060
    def module(name, z, high, out=.0060, wide=.1400, kind=None):
        block(kit, name, K, face, (wide, high, out - deep if lv == 0 else out - deep), .0045, .0014, lv, lods, (COLUMN, up(z)), deep, kind=kind)
        return on(out, COLUMN, z)
    # The readout, behind its rim.
    top = module("readout", 1.6350, .0620)
    moulding(kit, "readout rim", K, top, hole(.1100, .0360, .003, n), [(.0050, 0.), (.0040, .0022), (.0008, .0022), (0., .0012), (0., .0004)], lods, wear=False) if lv == 0 else None
    art.flat({"A": "display", "B": "display full", "C": "display change"}[form], top, (.1080, .0373), (0., 0.), .0003)
    top = module("how to", 1.5540, .0860)
    art.flat("steps", top, (.1260, .0770))
    top = module("keypad", 1.4410, .1260, kind=TOUCHED)
    if lv == 0:
        for k, key in enumerate(KEYS):
            cap(kit, art, ("key", key), K, top, (.0330, .0158), ((k % 3 - 1) * .0400, .0490 - .0196 * (k // 3)), .0032, lods, kind=TOUCHED)
    else:
        for k, key in enumerate(KEYS): art.flat(("key", key), top, (.0306, .0134), ((k % 3 - 1) * .0400, .0490 - .0196 * (k // 3)), .0006)
    # Coins: a steel plate with a slot, a push button that gives them back.
    top = module("coins", 1.3130, .1120)
    block(kit, "coin plate", "Prop_StainlessSatin", top, (.0400, .0620, .0030), .0040, .0012, lv, lods, (-.0380, .0160))
    Body().fill(rounded(.0042, .0300, .0020, 2, (-.0380, .0160)), [], top, .0032).made(kit, "coin slot", "Prop_Rubber", lods, wear=False)
    if lv == 0:
        moulding(kit, "coin slot rim", "Prop_Chrome", top, hole(.0042, .0300, .0020, 3, (-.0380, .0160)), [(.0052, .0030), (.0046, .0052), (.0014, .0052), (0., .0034)], lods, wear=False)
        for v in (-.0090, .0410): screw(kit, lambda u, w, o=0., t=top: t(u, w, o + .0030), (-.0380, v), .0026, lods, turn=v * 50.)
        ring = lambda r, o: [top(u, v, o) for u, v in circle(r, 20, (.0320, .0180))]
        Body().rings([ring(.0150, .0026), ring(.0160, .0014), ring(.0162, 0.)]).rings([ring(.0150, .0026), ring(.0128, .0026), ring(.0122, .0004)]).made(kit, "return ring", "Prop_Chrome", lods, wear=False)
        Body().rings([ring(.0100, .0082), ring(.0112, .0074), ring(.0114, .0004)]).fill(circle(.0100, 20, (.0320, .0180)), [], top, .0082).made(kit, "return button", "Prop_StainlessSatin", lods, wear=False)
    else: block(kit, "return button", "Prop_StainlessSatin", top, (.0300, .0300, .0060), .0140, .0010, 1, lods, (.0320, .0180))
    art.flat("coin words", top, (.1200, .0300), (0., -.0370), span=(0., .0, 1., 1.) if False else (0., .48, 1., 1.))
    # Bills: a mouth that stands out, with guides and an arrow in light.
    top = module("bills", 1.1520, .1980)
    art.flat("bill", top, (.1120, .0610 * 1.1), (0., .0560))
    block(kit, "bill mouth", K, top, (.1160, .0740, .0260), .0100, .0046, lv, lods, (0., -.0400), kind=TOUCHED)
    lip = on(.0320, COLUMN, 1.1120)
    Body().fill(rounded(.0780, .0070, .0030, 3, (0., .0060)), [], lip, .0003).made(kit, "bill slot", "Prop_Rubber", lods, wear=False)
    if lv == 0:
        block(kit, "bill tongue", K, lip, (.0700, .0200, .0080), .0050, .0030, 0, lods, (0., -.0100), 0., kind=TOUCHED)
        for x in (-.0440, .0440): block(kit, "bill guide", K, lip, (.0060, .0300, .0060), .0028, .0020, 1, lods, (x, .0000))
    for z, turn in ((.9930, {"A": 0., "B": 1.4, "C": -1.}[form]),): art.flat("refund", on(-.0060 + .0002, COLUMN, z), (.1180, .0720), (0., 0.), .0003, turn)
    # The lock: a cup in the door, a T that folds into it.
    top = module("lock plate", .8980, .0880, .0040)
    ring = lambda r, o, m=(28, 12)[lv]: [top(u, v, o) for u, v in circle(r, m)]
    Body().rings([ring(.0270, .0026), ring(.0292, .0020), ring(.0300, 0.)]).rings([ring(.0270, .0026), ring(.0246, .0022), ring(.0238, .0004)]).made(kit, "lock ring", "Prop_Chrome", lods, wear=False)
    Body().fill(circle(.0240, (28, 12)[lv]), [], top, .0004).made(kit, "lock cup", "Prop_Rubber", lods, wear=False)
    tilt = math.radians({"A": 0., "B": 0., "C": 8.}[form])
    bar = lambda u, v, o=0.: top(u * math.cos(tilt) - v * math.sin(tilt), u * math.sin(tilt) + v * math.cos(tilt), o)
    block(kit, "lock bar", "Prop_StainlessSatin", bar, (.0440, .0120, .0080), .0055, .0026, lv, lods, (0., 0.), 0., kind=TOUCHED)
    if lv == 0:
        knob = lambda r, o: [top(u, v, o) for u, v in circle(r, 18)]
        Body().rings([knob(.0080, .0120), knob(.0092, .0110), knob(.0094, .0020)]).fill(circle(.0080, 18), [], top, .0120).made(kit, "lock core", "Prop_Chrome", lods, wear=False)
        Body().fill(rounded(.0014, .0075, .0006, 1), [], top, .0122).made(kit, "keyhole", "Prop_Rubber", lods, wear=False)
    # The cup for change: a scoop behind a hood.
    top = module("change plate", .7800, .1080)
    moulding(kit, "change rim", "Prop_StainlessSatin", top, hole(.0800, .0600, .010, n, (0., -.0020)), [(.0080, 0.), (.0070, .0034), (.0020, .0040), (0., .0028), (-.0006, -.0002)], lods, wear=False)
    Body().fill(rounded(.0810, .0610, .010, n, (0., -.0020)), [], top, .0003).made(kit, "change dark", "Prop_Rubber", lods, wear=False)
    block(kit, "change door", K, top, (.0760, .0330, .0030), .0050, .0012, lv, lods, (0., .0110), .0004, kind=TOUCHED)
    if lv == 0:
        for k in range(3): block(kit, "change step", "Prop_StainlessSatin", top, (.0720, .0050, .0012), .0010, .0005, 2, lods, (0., -.0120 - .0070 * k), .0003)
        art.flat("listed", on(-.0058, COLUMN, .6900), (.0480, .0360), (-.030, .0), .0002, -3.)
    art.made(kit, "prints", ART, lods)
    # What people left on it.
    plane = lambda x, z: s.front(FACE, x, z)
    paper(kit, "asset tag", plane(.3600, .5400), (0., 0.), (.0420, .0160), {"A": .6, "B": -1.5, "C": 1.}[form], P, lods, lv, TAG, own("vending tag " + form, 2))
    if form == "B": paper(kit, "note", s.front(FACE - .0066, COLUMN, .0), (-.012, 1.5260), (.0760, .0760), 3., P, lods, lv, NOTE, own("vending note", 4), .0070, .0004)
    # The hinge side.
    for z in (.1500, .9500, 1.7300) if lv == 0 else ():
        s.cable(kit, "hinge", "Prop_Chrome", [Vector((-.4495, DOOR + .004, z + d)) for d in (-.0350, .0350)], .0062, 10, lods)


def cabinet(kit, form, lv, lods):
    STEEL, K = worn("Prop_SteelBlack"), worn("Prop_PlasticBlack")
    n = (4, 1)[lv]
    zc, tall = (H + FLOOR) / 2., H - FLOOR
    front_, back_ = DOOR + .0060, BACK
    line = lambda inset: rounded(W - .004 - 2. * inset, tall - 2. * inset, max(.006 - inset, 1e-4), n)
    ring = lambda y, inset: [s.front(y, 0., zc)(u, v) for u, v in line(inset)]
    shell = Body().rings([ring(front_, .022), ring(front_, .0015), ring(front_ + .0015, 0.), ring(back_ - .0015, 0.), ring(back_, .0015), ring(back_, .016), ring(back_ - .0060, .016)])
    shell.made(kit, "cabinet", STEEL, lods)
    Body().rings([ring(front_ + .0005, .020), ring(DOOR - .020, .020)]).made(kit, "door gasket", "Prop_Rubber", lods, wear=False)
    rear = s.back(back_ - .0060, 0., zc)
    Body().fill(lambda d: rounded(W - .036 - 2. * d, tall - .032 - 2. * d, .002, 1), [], rear).made(kit, "back panel", STEEL, lods)
    for plane, sign in ((s.right(W / 2. - .002, .068, zc), 1), (s.left(-W / 2. + .002, .068, zc), -1)):
        # The side is one sheet, stiffened by a field pressed out of it, and a strip that covers its foot.
        if lv == 0: block(kit, "side field", STEEL, plane, (.5900, 1.4600, .0016), .0200, .0016, 0, lods, (0., .060))
        block(kit, "side foot", STEEL, plane, (.6900, .0900, .0018), .0020, .0010, 1, lods, (0., -tall / 2. + .0500))
        if lv == 0:
            for u in (-.3300, -.1100, .1100, .3300): screw(kit, lambda a, b, o=0., p=plane: p(a, b, o + .0018), (u, -tall / 2. + .0760), .0040, lods, turn=u * 5.)
            for v in (-.66, -.22, .22, .66): screw(kit, plane, (.3300 * sign, v), .0036, lods, turn=v * 8.)
    rear = s.back(back_ - .0060, 0., 0.)
    louvres(kit, "rear louvre", STEEL, rear, .5200, .0300, 8 if lv == 0 else 4, lods, (0., 1.5200), .0070, VENT, "Prop_Rubber" if lv == 0 else None)
    louvres(kit, "rear louvre", STEEL, rear, .5200, .0300, 6 if lv == 0 else 3, lods, (0., .3300), .0070, VENT, "Prop_Rubber" if lv == 0 else None)
    if lv == 0:
        art = Print(at)
        art.flat("rating", rear, (.0960, .0720), (.2400, 1.0600))
        art.made(kit, "rating plate", ART, lods)
        for u in (-.4000, 0., .4000):
            for z in (.1000, 1.7800): screw(kit, rear, (u, z), .0044, lods, hexagon=True)
    cord = [(.3000, back_ - .004, .2000), (.3000, back_ + .012, .1940), (.3020, back_ + .0180, .1500), (.3060, back_ + .0190, .0500), (.3180, back_ + .0180, .0120), (.3600, back_ + .0150, .0052), (.4100, back_ + .0120, .0052)]
    s.cable(kit, "power cord", "Prop_Rubber", s.curve(cord, (5, 2)[lv]), .0048, (9, 4)[lv], lods)
    block(kit, "cord clamp", K, s.back(back_ - .006, 0., 0.), (.0340, .0240, .0120), .0050, .0020, lv, lods, (-.3000, .2000))
    Body().fill(rounded(W - .03, BACK - DOOR - .03, .002, 1), [], lambda u, v, o=0.: Vector((u, (BACK + DOOR) / 2. - v, FLOOR - o + .001))).made(kit, "underside", STEEL, lods, wear=False)
    for x in (-.3900, .3900):
        for y in (-.2200, .3700): foot(kit, x, y, FLOOR + .004, lods, lv)


def machine(kit, form):
    use(kit)
    data = s.dress(kit, "Kit_VendingMachine")
    for lv, lods in ((0, "0"), (1, "1")):
        cabinet(kit, form, lv, lods)
        door(kit, form, lv, lods)
        stock(kit, form, lv, lods)
    stands(kit)
    s.fits(kit, data)


def build_VendingMachine(kit): machine(kit, "A")
def build_VendingMachine__B(kit): machine(kit, "B")
def build_VendingMachine__C(kit): machine(kit, "C")
