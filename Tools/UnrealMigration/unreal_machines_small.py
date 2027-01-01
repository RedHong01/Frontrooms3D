"""Kit_WallClock and Kit_RadioCharger: an office's round wall clock and a charger for one two-way radio, about 1990, for the Unreal build only.

The clock is the plain 12 1/2 inch kind with a quartz movement: a black moulded case with a round rim, a bulged glass in a step behind it, a
white card with figures and a track of sixty minutes, tapered hands. It shows the time that Unity's shows.
The charger is a wedge on a tray: a pocket with guide ribs and four spring contacts, a label with two lamps on the leaning front, a lead tied
up behind it; beside it lies a spare battery with its four contact plates. Its lamps are dark, and the pocket is empty.
"""
import math

from mathutils import Vector

import kitlib
import unreal_shapes as s
from unreal_machines import Print
from unreal_machines_copier_prints import at as print_at
from unreal_machines_parts import open_up, shape, strip, wedge
from unreal_shapes import Body, block, circle, hole, opening, rounded
from unreal_wear import TOUCHED, own, use, worn

MODELS = {"wall_clock": ("Kit_WallClock", "A"), "radio_charger": ("Kit_RadioCharger", "A")}
SMOOTH_ANGLE = 32.
DARK, CHROME, GLASS, PRINT = "Prop_Rubber", "Prop_Chrome", "Prop_Glass", "Prop_CopierPanel"
HEAVY = "TeXGyre/texgyreheros-bold.otf"


# ------------------------------------------------------------ the clock
def clock(kit):
    use(kit)
    data = s.dress(kit, "Kit_WallClock")
    CASE, CARD = worn("Prop_PlasticBlack"), worn("Prop_PlasticWhite")
    face, sides, lods = s.front(0.), 96, "0"
    ring = lambda r, w: [face(u, v, w) for u, v in circle(r, sides)]
    # The case: from the step of the glass over the rim, down the side, which draws in a little towards the wall.
    rim = [(.1474, .0436), (.1484, .0438), (.1487, .0444), (.1487, .0474), (.1491, .0486), (.1502, .0491), (.1566, .0491), (.1586, .0484), (.1597, .0468), (.1600, .0448), (.1600, .0300), (.1590, .0060), (.1582, .0020), (.1566, .0000)]
    Body().rings([ring(r, w) for r, w in rim], close=True).made(kit, "case", CASE, lods, TOUCHED, wear=False)
    Body().rings([ring(.1474, .0436), ring(.1468, .0428), ring(.1466, .0290)], inward=True).made(kit, "case wall", CASE, lods, wear=False)
    dial = .0296
    Body().fill(circle(.1470, sides), [], face, dial).made(kit, "dial", CARD, lods, None, own("clock dial", 0), wear=False)
    # Sixty strokes, every fifth a heavy one, and the figures.
    marks = Body()
    for k in range(60):
        a = math.radians(6. * k)
        w, r0, r1 = (.0019, .1292, .1400) if k % 5 == 0 else (.0005, .1340, .1400)
        across, along = (math.cos(a), -math.sin(a)), (math.sin(a), math.cos(a))
        marks.mesh.faces.new([marks.mesh.verts.new(face(x * across[0] + r * along[0], x * across[1] + r * along[1], dial + .0002)) for x, r in ((-w, r0), (w, r0), (w, r1), (-w, r1))])
    marks.made(kit, "minute track", DARK, lods, wear=False)
    for k in range(1, 13):
        a = math.radians(30. * k)
        s.letters(kit, "figure", str(k), .0360, face, DARK, lods, HEAVY, (.1100 * math.sin(a), .1100 * math.cos(a)), dial + .0002, .92, resolution=4)

    def hand(name, outline, turn, w, thick, slot):
        a = math.radians(turn)
        line = [(x * math.cos(a) + z * math.sin(a), -x * math.sin(a) + z * math.cos(a)) for x, z in outline]
        Body().rings([[face(u, v, w + thick) for u, v in line], [face(u, v, w) for u, v in line]]).fill(line, [], face, w + thick).made(kit, name, slot, lods, wear=False)
    hand("hour hand", [(-.0046, -.0200), (.0046, -.0200), (.0038, .0720), (-.0038, .0720)], 30. * (10. + 8.6 / 60.), dial + .0022, .0009, CASE)
    hand("minute hand", [(-.0036, -.0240), (.0036, -.0240), (.0024, .1160), (-.0024, .1160)], 6. * (8. + 37. / 60.), dial + .0042, .0009, CASE)
    hand("second hand", [(-.0017, -.0360), (.0017, -.0360), (.0012, -.0060), (.0005, .1240), (-.0005, .1240), (-.0012, -.0060)], 6. * 37., dial + .0060, .0006, "Prop_PlasticRed")
    knob = lambda r, w: [face(u, v, w) for u, v in circle(r, 14)]
    Body().rings([knob(.0026, dial + .0086), knob(.0048, dial + .0080), knob(.0056, dial + .0068), knob(.0056, dial)]).fill(circle(.0026, 14), [], face, dial + .0086).made(kit, "centre cap", "Prop_PlasticRed", lods, wear=False)
    # The glass bulges by six millimetres.
    bulge = lambda r: .0436 + .0050 * (1. - (r / .1480) ** 2)
    Body().rings([ring(r, bulge(r)) for r in (.0300, .0600, .0880, .1120, .1320, .1480)]).fill(circle(.0300, sides), [], face, bulge(.0300)).made(kit, "glass", GLASS, lods, wear=False)
    s.fits(kit, data)


# ------------------------------------------------------------ the charger
TOP = .0480


def charger(kit):
    use(kit)
    data = s.dress(kit, "Kit_RadioCharger")
    for name in ("station", "budget"): kit.meta[name] = data[name]
    B = worn("Prop_PlasticBlack")
    for lv, lods in ((0, "0"), (1, "1")):
        n = (3, 1)[lv]
        art = Print(print_at)
        plan = lambda inset, z: [Vector((x, y, z)) for x, y in rounded(.0826 - 2. * inset, .1020 - 2. * inset, .0040, n)]
        Body().rings([plan(0., .0054), plan(0., .0024), plan(.0008, .0016)], close=True).made(kit, "tray", B, lods)
        for x in (-.0320, .0320):
            for y in (-.0410, .0410):
                ring = lambda r, z, x=x, y=y: [Vector((x + u, y + v, z)) for u, v in circle(r, (12, 6)[lv])]
                Body().rings([ring(.0052, .0018), ring(.0052, .0005), ring(.0046, 0.)], close=True).made(kit, "foot", DARK, lods, wear=False)
        line = shape([(-.0520, .0050), (.0514, .0050), (.0522, TOP), (-.0130, TOP), (-.0524, .0205)], [.0008, .0008, .0040, .0050, .0040], (4, 1)[lv])
        body = wedge(line, -.0424, .0424, .0030, .0030, lv)
        deck, well = s.top(TOP, 0., .0190), (.0600, .0370)
        open_up(body, deck, [opening(kit, "pocket", body, deck, hole(well[0], well[1], .0050, (4, 1)[lv]), .0330, lv, .0016, B, lods, kind=TOUCHED)])
        # The leaning front: u across, v up it.
        low, high = Vector((0., -.0524, .0205)), Vector((0., -.0130, TOP))
        up = (high - low).normalized()
        ahead = Vector((0., -up.z, up.y))
        middle = (low + high) / 2.
        slope = lambda u, v, w=0.: middle + Vector((u, 0., 0.)) + up * v + ahead * w
        open_up(body, slope, [opening(kit, "label seat", body, slope, hole(.0640, .0160, .0012, n), .0007, lv, .0004, None, lods)])
        body.made(kit, "charger", B, lods, None, own("charger", 0))
        art.flat("charger label", slope, (.0640, .0160), (0., 0.), -.0006)
        for u, cell in ((-.0275, "lamp"), (.0040, "lens")):
            spot = lambda r, w, u=u: [(art.mesh.verts.new(slope(u + x, y, w)), print_at(cell, .5, .5)) for x, y in circle(r, (10, 6)[lv])]
            a, b = spot(.0021, -.0005), spot(.0013, .0006)
            art.face(b)
            for i in range(len(a)): art.face([a[i], a[(i + 1) % len(a)], b[(i + 1) % len(a)], b[i]])
        # In the pocket: two guide ribs at each end, and four springs that lean out of the rear wall.
        back = .0190 + well[1] / 2.
        for x in (-.0262, .0262): block(kit, "guide rib", B, s.front(back, x, TOP - .0150), (.0026, .0240, .0030), .0006, .0005, max(lv, 1), lods)
        for k in range(4):
            x = -.0135 + .0090 * k
            strip(kit, "contact", CHROME, [(x, back - .0002, TOP - .0110), (x, back - .0040, TOP - .0190), (x, back - .0042, TOP - .0215), (x, back - .0006, TOP - .0300)], .0042, .0006, lods, (1., 0., 0.), wear=False)
        if lv == 0:
            for x in (-.0320, .0320): block(kit, "pocket lip", B, s.top(TOP, x, .0190), (.0030, .0240, .0008), .0012, .0006, 2, lods, kind=TOUCHED)
        # ---- the spare battery, on its back
        x, y, size = -.0752, -.0060, (.0540, .0620, .0270)
        for part, y0, y1 in (("battery", -.0310, .0166), ("battery cap", .0172, .0310)):
            block(kit, part, B, s.top(0., x, y + (y0 + y1) / 2.), (size[0], y1 - y0, size[2]), .0030, .0020, lv, lods, kind=TOUCHED, number=own("spare battery", 0))
        over = s.top(size[2], x, y)
        art.flat("battery label", over, (.0340, .0188), (0., -.0130), .0002)
        for k in range(4): block(kit, "battery plate", CHROME, over, (.0062, .0062, .0006), .0004, .0003, 2, lods, (-.0156 + .0104 * k, .0076))
        art.made(kit, "prints", PRINT, lods)
        # ---- the lead: out of the back, and tied up in a small coil as somebody put it away. No end of it shows.
        cx, cy, r, per = -.0290, .0790, .0182, (16, 9)[lv]
        loops = []
        for k in range(int(2.7 * per) + 1):
            a = math.radians(-20.) + 2. * math.pi * k / per
            wave = .0011 * math.sin(2.3 * a) + .0007 * math.sin(.7 * a + 1.)
            loops.append(Vector((cx + (r + wave) * math.cos(a), cy + (r * .92 + wave) * math.sin(a), .0018 + .0035 * k / per)))
        lead = s.curve([Vector((.0060, .0500, .0130)), Vector((.0060, .0570, .0112)), Vector((.0020, .0648, .0040)), loops[0]], (5, 2)[lv])
        s.cable(kit, "lead", B, lead[:-1] + loops, .0017, (6, 4)[lv], lods)
        block(kit, "lead tie", DARK, s.top(0., cx - r, cy), (.0086, .0036, .0124), .0016, .0010, max(lv, 1), lods)
        if lv == 0: block(kit, "lead bush", B, s.back(.0514, .0060, .0130), (.0086, .0086, .0040), .0030, .0012, 2, lods)
    s.fits(kit, data)


def build_WallClock(kit): clock(kit)
def build_RadioCharger(kit): charger(kit)
