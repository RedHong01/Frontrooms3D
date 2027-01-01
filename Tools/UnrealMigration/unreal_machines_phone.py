"""Kit_DeskPhone and Kit_DeskPhone_Corded: the desk telephones of an office with its own exchange, about 1990, for the Unreal build only.

Two sets were looked at. The first has two deep wells for the handset with slots between them, a card under a clear sheet with the keys of
the lines, the dial below it and four fixed keys beside the dial (forms A and C). The second has a broad speaker over its whole upper half,
two rows of keys with a strip of paper between them and a three-cornered lamp (form B). Both are a wedge of two covers on a tray.

Every set is dead, as Unity's: dark window, dark lamps, the cord to the wall not plugged in.
"""
import math
import random

import bmesh
from mathutils import Vector

import kitlib
import unreal_shapes as s
from unreal_computers import paper
from unreal_machines import Print
from unreal_machines_copier_prints import at as print_at
from unreal_machines_parts import open_up, ribs, shape, wedge
from unreal_shapes import Body, block, circle, hole, opening, rounded
from unreal_wear import NOTE, TOUCHED, own, use, worn

MODELS = {"desk_phone": ("Kit_DeskPhone", "ABC"), "desk_phone_corded": ("Kit_DeskPhone_Corded", "A")}
SMOOTH_ANGLE = 32.
kitlib.register_slot("Prop_GlassCRT", (.02, .03, .03), .1)
kitlib.register_slot("Prop_CopierPanel", (.5, .5, .46), .4)

PRINT, DARK, GLASS = "Prop_CopierPanel", "Prop_Rubber", "Prop_GlassCRT"
HALF = .1003                                            # half the width
SEAM = -.0337                                           # where the two covers meet
RISE = .0275 / .2100                                    # the slope of the deck
TILT = math.atan(RISE)
LEVEL = .04638                                          # its height in the middle
FLOOR = .0110                                           # where the covers end and the tray begins
MIDDLE = -.0018                                         # the middle of the handset, up the slope
REST = -.0677                                           # and across


def deck(u, v, w=0.):
    """The sloping top: u across, v up the slope, w out of it."""
    return Vector((u, v * math.cos(TILT) - w * math.sin(TILT), LEVEL + v * math.sin(TILT) + w * math.cos(TILT)))


def moved(u0, v0, w0=0.): return lambda u, v, w=0.: deck(u0 + u, v0 + v, w0 + w)


def cover(x0, x1, e0, e1, lv):
    """One of the two covers, from x0 to x1."""
    return wedge(shape([(-.1088, FLOOR), (.1084, FLOOR), (.1096, LEVEL + .1096 * RISE), (-.1102, LEVEL - .1102 * RISE)], [.0008, .0008, .0060, .0045], (4, 1)[lv]), x0, x1, e0, e1, lv)


def key(art, cell, plane, size, at, high, lv, lean=.0006, out=0., border=.10, soft=0.):
    """A key from one piece: its print on top, and its flanks in the colour of the print's rim. soft: how round its upper edge is."""
    w, h = size
    outline = (lambda d, r: rounded(w - 2. * d, h - 2. * d, r, 1, at)) if lv == 0 else (lambda d, r: [(at[0] + x * (w / 2. - d), at[1] + y * (h / 2. - d)) for x, y in ((1, -1), (1, 1), (-1, 1), (-1, -1))])
    soft = soft if lv == 0 else 0.
    top = lean + soft
    rows = [(outline(0., .0012), 0.)] + ([(outline(lean, .0012), high - soft)] if soft else []) + [(outline(top, .0009), high)]
    place = lambda p: print_at(cell, .5 + (p[0] - at[0]) / (w - 2. * top), .5 + (p[1] - at[1]) / (h - 2. * top))
    spot = lambda p, z, uv: (art.mesh.verts.new(plane(p[0], p[1], out + z)), uv)
    rim, up, n = print_at(cell, .5, border), rows[-1][0], len(rows[0][0])
    for (a, za), (b, zb) in zip(rows, rows[1:]):
        for i in range(n): art.face([spot(a[i], za, rim), spot(a[(i + 1) % n], za, rim), spot(b[(i + 1) % n], zb, rim), spot(b[i], zb, rim)])
    if lv: art.face([spot(p, high, place(p)) for p in up])
    else:
        for i in range(n): art.face([spot(at, high - .0004, print_at(cell, .5, .5)), spot(up[i], high, place(up[i])), spot(up[(i + 1) % n], high, place(up[(i + 1) % n]))])


def gaps(kit, plane, holes, lods, out=.0001):
    """The dark line round keys that stand in openings."""
    body = Body()
    for (w, h), (u, v) in holes: body.mesh.faces.new([body.mesh.verts.new(plane(u + x * (w / 2. + .0006), v + y * (h / 2. + .0006), out)) for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
    body.made(kit, "key gap", DARK, lods, wear=False)


# ------------------------------------------------------------ the handset
# Along it from its middle: half width, underside, back. Metres; the same towards both ends.
LINE = [(.0000, .0180, .0092, .0262), (.0200, .0180, .0091, .0262), (.0380, .0188, .0087, .0264), (.0448, .0202, .0074, .0267), (.0482, .0212, .0038, .0269), (.0502, .0219, -.0030, .0270),
        (.0526, .0224, -.0080, .0271), (.0560, .0227, -.0092, .0273), (.0745, .0229, -.0094, .0274), (.0900, .0227, -.0092, .0268), (.0942, .0221, -.0084, .0256), (.0963, .0207, -.0066, .0236), (.0971, .0184, -.0040, .0208)]


def handset(kit, lv, lods, P):
    """Two pods and a slimmer grip, its back a little arched."""
    take = range(len(LINE)) if lv == 0 else (0, 3, 5, 7, 9, 12)
    line = [LINE[k] for k in take]
    line = [(t, h, b, u, 1.) for t, h, b, u in line[:0:-1]] + [(-t, h, b, u, 1.) for t, h, b, u in line]
    place = moved(REST, MIDDLE)
    n = (3, 1)[lv]
    rows = []
    for t, h, b, u, _ in line:
        end = abs(t) > .0960
        rows.append([place(-p, t, q) for p, q in shape([(-h, b), (h, b), (h, u), (-h, u)], [.0036, .0036, .0068, .0068] if not end else [.0030, .0030, .0058, .0058], n)(0.)])
    body = Body().rings(rows, close=True)
    body.mesh.faces.new([body.mesh.verts.new(p) for p in rows[0]])
    bmesh.ops.remove_doubles(body.mesh, verts=body.mesh.verts[:], dist=1e-6)
    body.made(kit, "handset", P, lods, TOUCHED, own("phone handset", 0), wear=False)
    if lv: return
    # The joint of its two shells.
    seam = Body()
    for way in (1., -1.):
        made = [[seam.mesh.verts.new(place(way * (h + .00012), t, min(max(.0130, b + .0075), u - .0085) + d)) for d in (-.0003, .0003)] for t, h, b, u, _ in line]
        for a, b in zip(made, made[1:]): seam.mesh.faces.new((a[0], a[1], b[1], b[0])[::int(way)])
    # It runs round the ends too.
    t, h, b, u = LINE[-1]
    high = min(max(.0130, b + .0075), u - .0085)
    for way in (1, -1): seam.mesh.faces.new([seam.mesh.verts.new(place(x * h, way * (t + .00012), high + d)) for x, d in ((-1., -.0003), (1., -.0003), (1., .0003), (-1., .0003))][::-way])
    seam.made(kit, "handset joint", DARK, lods, wear=False)


# ------------------------------------------------------------ the cords
def coil(kit, slot, points, lods, lv, radius=.0037, wire=.0015, pitch=.0040, turn=8):
    """A coiled cord along points: a helix of a round wire; at the far level a ribbed sleeve of the same size."""
    line = s.curve(points, 10)
    far = [0.]
    for a, b in zip(line, line[1:]): far.append(far[-1] + (b - a).length)
    frames, side = [], None
    for i, p in enumerate(line):
        ahead = (line[min(i + 1, len(line) - 1)] - line[max(i - 1, 0)]).normalized()
        if side is None: side = ahead.orthogonal().normalized()
        side = (side - ahead * side.dot(ahead)).normalized()
        frames.append((p, side.copy(), ahead.cross(side)))

    def spot(q):
        k = 0
        while k < len(far) - 2 and far[k + 1] < q: k += 1
        t = (q - far[k]) / max(far[k + 1] - far[k], 1e-9)
        return tuple(x.lerp(y, t) for x, y in zip(frames[k], frames[k + 1]))
    if lv:
        count, body, rows = 22, Body(), []
        for k in range(count + 1):
            p, n, b = spot(far[-1] * k / count)
            r = (radius + wire) * (1. if k % 2 else .82)
            rows.append([p + (n * math.cos(a) + b * math.sin(a)) * r for a in (2. * math.pi * i / 6 for i in range(6))][::-1])
        return body.rings(rows).made(kit, "coil", slot, lods, wear=False)
    steps = int(far[-1] / pitch * turn)
    rows = []
    for k in range(steps + 1):
        p, n, b = spot(far[-1] * k / steps)
        a = 2. * math.pi * k / turn
        rows.append(p + (n * math.cos(a) + b * math.sin(a)) * radius)
    return s.cable(kit, "coil", slot, rows, wire, 4, lods)


def flat_cord(kit, slot, points, width, thick, lods, steps):
    """A flat cord that lies on a desk."""
    line, body, rows = s.curve(points, steps), Body(), []
    for i, p in enumerate(line):
        ahead = (line[min(i + 1, len(line) - 1)] - line[max(i - 1, 0)]).normalized()
        across = Vector((-ahead.y, ahead.x, 0.)).normalized() * width / 2.
        up = Vector((0., 0., thick / 2.))
        rows.append([p + across - up, p - across - up, p - across + up, p + across + up])
    body.rings(rows, close=True).made(kit, "line cord", slot, lods, wear=False)
    return line


def cords(kit, form, lv, lods, P, art):
    """The coiled cord from the handset's lower end to the jack under the front corner, and the flat one out of the back."""
    start = deck(REST, MIDDLE - .0966, .0050)
    lead = [start + Vector((0., .0020, 0.)), start + Vector((.0005, -.0060, -.0006)), start + Vector((.0020, -.0115, -.0052))]
    low = .0054
    run = {"A": [(.0160, -.1178), (.0330, -.1210), (.0340, -.1262), (.0120, -.1302), (-.0250, -.1290), (-.0560, -.1304), (-.0780, -.1286)],
           "B": [(-.0180, -.1182), (.0020, -.1206), (.0050, -.1258), (-.0120, -.1300), (-.0420, -.1296), (-.0780, -.1286)],
           "C": [(.0300, -.1176), (.0640, -.1188), (.0790, -.1232), (.0700, -.1290), (.0380, -.1302), (.0060, -.1268), (-.0240, -.1302), (-.0520, -.1290), (-.0780, -.1290)]}[form]
    path = [lead[-1], Vector((-.0600, -.1216, .0190)), Vector((-.0500, -.1206, .0074))] + [Vector((x, y, low)) for x, y in run]
    coil(kit, P, path, lods, lv, pitch=.0047 if form == "C" else .0040)
    s.cable(kit, "cord lead", P, s.curve(lead, (4, 1)[lv]), .0016, (6, 4)[lv], lods)
    s.cable(kit, "cord tail", P, s.curve([path[-1], Vector((-.0868, -.1250, .0050)), Vector((-.0900, -.1150, .0062)), Vector((-.0900, -.1040, .0070))], (4, 1)[lv]), .0016, (6, 4)[lv], lods)
    if lv == 0: block(kit, "cord plug", P, lambda u, v, w=0.: deck(REST + u, MIDDLE - .0964 - w, .0050 + v), (.0092, .0076, .0038), .0010, .0006, 2, lods)
    back = {"A": [(.0450, .1060, .0090), (.0460, .1180, .0040), (.0400, .1330, .0014), (.0210, .1480, .0014), (-.0060, .1560, .0014), (-.0260, .1650, .0014), (-.0330, .1760, .0016)],
            "B": [(.0450, .1060, .0090), (.0440, .1190, .0036), (.0520, .1350, .0014), (.0560, .1520, .0014), (.0430, .1660, .0014), (.0200, .1740, .0016)],
            "C": [(.0450, .1060, .0090), (.0450, .1180, .0040), (.0330, .1300, .0014), (.0320, .1460, .0014), (.0560, .1530, .0014), (.0700, .1640, .0014), (.0640, .1770, .0016)]}[form]
    line = flat_cord(kit, worn("Prop_PlasticGrey"), [Vector(p) for p in back], .0050, .0024, lods, (4, 1)[lv])
    # The plug at its end, with its little spring tongue.
    end, ahead = line[-1], (line[-1] - line[-2]).normalized()
    ahead.z = 0.
    ahead.normalize()
    across = Vector((ahead.y, -ahead.x, 0.))
    plug = lambda u, v, w=0.: Vector((end.x, end.y, 0.)) + across * u + ahead * v + Vector((0., 0., w))
    key(art, "grey key", plug, (.0096, .0130), (0., .0055), .0060, lv, .0003, .0004)
    if lv == 0:
        tongue = [(art.mesh.verts.new(plug(u, v, w)), print_at("grey key", .5, .5)) for u, v, w in ((-.0016, .0015, .0092), (.0016, .0015, .0092), (.0016, .0115, .0064), (-.0016, .0115, .0064))]
        art.face(tongue)
        art.face([(art.mesh.verts.new(p.co), at) for p, at in tongue[::-1]])
        # Where the cord comes out of the back: a dark notch, and the plug in it.
        Body().fill([(-.0070, .0034), (.0070, .0034), (.0070, .0124), (-.0070, .0124)], [], s.back(.1091, .0450, 0.)).made(kit, "jack", DARK, lods, wear=False)
        block(kit, "jack plug", worn("Prop_PlasticGrey"), s.back(.1091, .0450, .0080), (.0094, .0062, .0026), .0006, .0004, 2, lods)


# ------------------------------------------------------------ the set
def phone(kit, form, base="Kit_DeskPhone"):
    use(kit)
    data = s.dress(kit, base)
    for name in ("station", "lineLamps"):
        if name in data: kit.meta[name] = data[name]
    P = worn({"A": "Prop_PlasticBeige", "B": "Prop_PlasticBlack", "C": "Prop_PlasticGrey"}[form])
    for lv, lods in ((0, "0"), (1, "1")):
        n = (3, 1)[lv]
        art = Print(print_at)
        # ---- the tray, its feet and its label
        plan = lambda inset, z: [Vector((x, y, z)) for x, y in rounded(2. * HALF - .0024 - 2. * inset, .2166 - 2. * inset, .0050, n, (0., -.0002))]
        Body().rings([plan(0., FLOOR + .0006), plan(0., .0040), plan(.0010, .0030)], close=True).made(kit, "tray", P, lods)
        for x in (-.0820, .0820):
            for y in (-.0900, .0900):
                ring = lambda r, z, x=x, y=y: [Vector((x + u, y + v, z)) for u, v in circle(r, (12, 6)[lv])]
                Body().rings([ring(.0070, .0032), ring(.0070, .0008), ring(.0062, 0.)], close=True).made(kit, "foot", DARK, lods, wear=False)
        under = lambda u, v, w=0.: Vector((-u, v, .0030 - w))
        art.flat("phone rating", under, (.0640, .0366), (0., .0100), .0002)
        # ---- the cover with the handset's wells
        left = cover(-HALF, SEAM - .0003, .0030, .0007, lv)
        wells = [opening(kit, "well", left, deck, hole(.0490, .0492, .0056, (4, 2)[lv], (REST, MIDDLE + way * .0740)), .0106, lv, .0016, P, lods, kind=TOUCHED) for way in (1., -1.)]
        u0, u1, v0, v1 = REST - .0240, REST + .0240, MIDDLE - .0400, MIDDLE + .0400
        field = lambda more: [(u1 + more, v0 - more), (u1 + more, v1 + more), (u0 - more, v1 + more), (u0 - more, v0 - more)]
        open_up(left, deck, [field] + wells)
        ribs(left, deck, u0, u1, v0, v1, .0078, .0022, .0026, 0., MIDDLE, lv > 0)
        left.made(kit, "handset cover", P, lods, None, own("phone cover", 0))
        # ---- the cover with the keys
        right = cover(SEAM + .0003, HALF, .0007, .0030, lv)
        (card if form != "B" else strip)(kit, form, lv, lods, P, art, right)
        right.made(kit, "key cover", P, lods, None, own("phone cover", 1))
        handset(kit, lv, lods, P)
        cords(kit, form, lv, lods, P, art)
        art.made(kit, "prints", PRINT, lods)
        if lv == 0 and form == "C": paper(kit, "note", moved(-.0085, .0850), (0., 0.), (.0380, .0380), -5., worn("Prop_PlasticWhite"), lods, lv, NOTE, own("phone note", 1), .0050, .0004)
    s.fits(kit, data)


DIAL = ("1", "2", "3", "4", "5", "6", "7", "8", "9", "*", "0", "#")


def card(kit, form, lv, lods, P, art, body):
    """Forms A and C: the window, the card with the keys of the lines, the dial and four fixed keys."""
    n = (3, 1)[lv]
    look = {"A": "taupe", "C": "pale"}[form]
    window, seat = hole(.0700, .0190, .0016, n, (.0560, .0865)), hole(.1180, .0760, .0016, n, (.0336, .0270))
    open_up(body, deck, [opening(kit, "window", body, deck, window, .0020, lv, .0008, GLASS, lods), opening(kit, "card seat", body, deck, seat, .0010, lv, .0005, None, lods)])
    art.flat("phone card " + form, deck, (.1180, .0760), (.0336, .0270), -.00095)
    for r in range(4):
        for c in range(3): key(art, "line key", deck, (.0170, .0062), (-.0030 + .0384 * c, .0530 - .0146 * r), .0026, lv, .0005, -.0010)
    for c, name in enumerate(("volume down", "volume up", "speaker")): key(art, name, deck, (.0200, .0074), (-.0030 + .0384 * c, -.0054), .0028, lv, .0005, -.0010)
    dial = [((.0146, .0124), (.0300 + .0208 * (k % 3), -.0270 - .0178 * (k // 3))) for k in range(12)]
    fixed = [((.0206, .0094), (-.0080, -.0270 - .0178 * k)) for k in range(4)]
    for name, (size, at) in zip(DIAL, dial): key(art, (look, name), deck, size, at, .0042, lv, .0006, soft=.0007)
    for name, (size, at) in zip(("feature", "conf", "transfer", "hold"), fixed): key(art, (look, name), deck, size, at, .0038, lv, .0006, soft=.0006)
    key(art, "lamp", deck, (.0130, .0046), (-.0190, .0950) if form == "A" else (.0850, .1004), .0014, lv, .0008)
    gaps(kit, deck, dial + fixed, lods)


def strip(kit, form, lv, lods, P, art, body):
    """Form B: the broad speaker, two rows of keys with a strip of paper between them, the dial and the volume bar, a lamp with three corners."""
    n = (3, 1)[lv]
    u0, u1, v0, v1 = -.0250, .0900, .0490, .0970
    # The speaker's left side leans, as the cover's shoulder does.
    field = lambda more: [(u1 + more, v0 - more), (u1 + more, v1 + more), (u0 - more, v1 + more), (u0 - more, v0 - more)]
    seat = hole(.0130, .1160, .0010, n, (.0630, -.0330))
    open_up(body, deck, [field, opening(kit, "strip seat", body, deck, seat, .0009, lv, .0005, None, lods)])
    ribs(body, deck, u0, u1, v0, v1, .0038, .0020, .0019, 0., v0 + .0024, lv > 0)
    art.flat("phone strip", deck, (.0130, .1160), (.0630, -.0330), -.00085)
    line = [((.0176, .0064), (.0440 + .0380 * c, .0180 - .0146 * r)) for r in range(8) for c in (0, 1)]
    dial = [((.0118, .0116), (-.0180 + .0160 * (k % 3), -.0190 - .0160 * (k // 3))) for k in range(12)]
    other = [((.0176, .0064), (-.0150, .0130)), ((.0100, .0064), (.0140, .0130)), ((.0460, .0076), (-.0020, -.0850))]
    for size, at in line:
        key(art, "grey key", deck, size, at, .0026, lv, .0005)
        # A dark little window between every key and the paper.
        art.flat("window", deck, (.0018, .0032), (at[0] + (.0107 if at[0] < .0630 else -.0107), at[1]), .0002)
    for name, (size, at) in zip(DIAL, dial): key(art, ("pale", name), deck, size, at, .0034, lv, .0005, soft=.0006)
    for name, (size, at) in zip((("pale", "hold"), "grey key", "volume bar"), other): key(art, name, deck, size, at, .0030, lv, .0005, soft=.0005)
    gaps(kit, deck, line + dial + other, lods)
    low = [(.0820, .0340), (.0930, .0340), (.0930, .0430)]
    mid, tint = (sum(p[0] for p in low) / 3., sum(p[1] for p in low) / 3.), print_at("lamp", .5, .5)
    up = [(mid[0] + (u - mid[0]) * .84, mid[1] + (v - mid[1]) * .84) for u, v in low]
    spot = lambda p, w: (art.mesh.verts.new(deck(p[0], p[1], w)), tint)
    art.face([spot(p, .0012) for p in up])
    for i in range(3): art.face([spot(low[i], 0.), spot(low[(i + 1) % 3], 0.), spot(up[(i + 1) % 3], .0012), spot(up[i], .0012)])


def build_DeskPhone(kit): phone(kit, "A")
def build_DeskPhone__B(kit): phone(kit, "B")
def build_DeskPhone__C(kit): phone(kit, "C")
def build_DeskPhone_Corded(kit): phone(kit, "A", "Kit_DeskPhone_Corded")
