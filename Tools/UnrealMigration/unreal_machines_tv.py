"""Kit_CRTTV_Station, Kit_TVWallBracket and Kit_TVCords: the television over a guard's desk, about 1985 to 1990, for the Unreal build only.

The set: one deep moulding round the tube with a dark funnel down to the glass, fields of fine slots for the loudspeakers beside it, a chin
with a button, a smoked window and two knobs on a strip of brushed metal; behind a dark joint the second moulding, which tapers to the neck.
The glass is Unity's to the last point, and so are the outer bounds: the game shows its film on it and hangs the set by them.
The shelf: folded sheet steel, seen from below. A wall plate with four lag screws, two cheeks, a tray with turned flanges and a lip, struts of
flattened tube, a strap over the set. The cords: a flat one with a moulded plug, and a round one for the aerial with crimped connectors.
"""
import math

import bmesh
from mathutils import Vector

import kitlib
import unreal_shapes as s
from unreal_machines import Print, screw
from unreal_machines_copier_prints import at as print_at
from unreal_machines_parts import box, ribs, shape, strip
from unreal_shapes import Body, block, circle, hole, opening, rounded, tell
from unreal_wear import TOUCHED, own, use, worn

MODELS = {"crt_tv_station": ("Kit_CRTTV_Station", "A"), "tv_wall_bracket": ("Kit_TVWallBracket", "A"), "tv_cords": ("Kit_TVCords", "A")}
SMOOTH_ANGLE = 32.
DARK, CHROME, METAL, SCREEN, PRINT, SMOKE = "Prop_Rubber", "Prop_Chrome", "Prop_Aluminium", "Prop_ScreenCRT", "Prop_CopierPanel", "Prop_GlassCRT"
kitlib.register_slot(SCREEN, (.03, .04, .04), .1)
kitlib.register_slot(SMOKE, (.02, .03, .03), .1)

# Unity's measures (crt_tv_station.py); the front is where the moulding's face is, and the glass hangs on it.
W, H, FOOT, FRONT = .6200, .5000, .0080, -.2400
TUBE, MIDDLE, ZC = (.4450, .3360), .2840, .2540
TIP, BACK = -.2601, .2410                               # the knobs' end and the aerial socket's


def set_(kit):
    use(kit)
    data = s.dress(kit, "Kit_CRTTV_Station")
    for name in ("station", "budget"): kit.meta[name] = data[name]
    P = worn("Prop_PlasticBeige")
    face = s.front(FRONT)
    for lv, lods in ((0, "0"), (1, "1"), (2, "2")):
        few = min(lv, 1)
        n = (5, 2, 1)[lv]
        art = Print(print_at)
        # ---- the front moulding
        outer = box(W, H - FOOT, .0130, n, (0., ZC))
        body = Body()
        edge = .0045
        body.rings(s.bevel(face, outer, edge, (4, 2, 1)[lv]) + [[face(u, v, -.0450) for u, v in outer(0.)], [face(u, v, -.0458) for u, v in outer(.0008)], [face(u, v, -.0458) for u, v in outer(.0100)]])
        tube = hole(TUBE[0], TUBE[1], .0200, (6, 3, 2)[lv], (0., MIDDLE))
        holes = [opening(kit, "tube rim", body, face, tube, .0044, few, .0030, None, lods)]
        fields = []
        for x in (-.26625, .26625):
            u0, u1, v0, v1 = x - .0245, x + .0245, MIDDLE - .1480, MIDDLE + .1480
            if lv < 2:
                holes.append(lambda more, a=u0, b=u1, c=v0, d=v1: [(b + more, c - more), (b + more, d + more), (a - more, d + more), (a - more, c - more)])
                fields.append((u0, u1, v0, v1))
            else: Body().fill([(u1, v0), (u1, v1), (u0, v1), (u0, v0)], [], face, .0004).made(kit, "speaker field", DARK, lods, wear=False)
        chin = .0620
        if lv < 2:
            # The chin's panel: a groove runs all round it.
            rim = box(.5600, .0840, .0030, n, (0., .0640))
            body.rings([[face(u, v, -d) for u, v in rim(m)] for m, d in ((0., 0.), (.0003, .0015), (.0010, .0015), (.0013, 0.))], inward=True)
            holes.append(lambda more: rim(-more))
            body.fill(lambda d: rim(.0013 + d), [opening(kit, "button seat", body, face, hole(.0300, .0150, .0020, (3, 1)[lv], (-.2350, chin)), .0030, lv, .0007, DARK, lods),
                                                 opening(kit, "window seat", body, face, hole(.0360, .0160, .0016, (3, 1)[lv], (-.1700, chin)), .0014, lv, .0005, SMOKE, lods),
                                                 opening(kit, "strip seat", body, face, hole(.1760, .0300, .0024, (3, 1)[lv], (.1800, chin - .0020)), .0016, lv, .0006, None, lods)], face)
        body.fill(lambda d: outer(edge + d), holes, face)
        for u0, u1, v0, v1 in fields: ribs(body, face, u0, u1, v0, v1, .0056, .0042, .0032, 0., v0 + .0038, lv > 0)
        body.made(kit, "front moulding", P, lods, None, own("tv front", 0))
        if lv == 0:
            slots = Body()
            for u0, u1, v0, v1 in fields:
                at = v0 + .0038
                while at + .0020 < v1:
                    slots.mesh.faces.new([slots.mesh.verts.new(face(u, v, -.0040)) for u, v in ((u0 + .0002, at - .0009), (u1 - .0002, at - .0009), (u1 - .0002, at + .0009), (u0 + .0002, at + .0009))])
                    at += .0056
            slots.made(kit, "speaker slots", DARK, lods, wear=False)
        # ---- the funnel down to the glass, and the glass
        BLACK = worn("Prop_PlasticBlack")
        line = [(0., -.0042), (.0008, -.0050), (.0070, -.0240), (.0082, -.0270), (.0090, -.0330)] if lv == 0 else [(0., -.0042), (.0090, -.0330)]
        Body().rings([[face(u, v, w) for u, v in tube(-inset)] for inset, w in line], inward=True).made(kit, "funnel", BLACK, lods, wear=False)
        tell(kit.bulged_panel(TUBE[0] + .006, TUBE[1] + .006, .020, (0, FRONT + .036, MIDDLE), SCREEN, segments=(28, 14, 7)[lv], name="screen glass"), lods, wear=False)
        # ---- the chin: a button, a plate without a name, the knobs on their strip
        block(kit, "power button", P, face, (.0280, .0130, .0044 if lv < 2 else .0020), .0016, .0012, lv, lods, (-.2350, chin), -.0026 if lv < 2 else 0., kind=TOUCHED)
        if lv < 2: block(kit, "plate", METAL, face, (.0780, .0120, .0010), .0012, .0004, 1, lods, (0., .0820), 0.)
        art.flat("tv strip", face, (.1760, .0300), (.1800, chin - .0020), -.0015 if lv < 2 else .0004)
        if lv == 0:
            for name, x in (("POWER", -.2350),): s.letters(kit, "word", name, .0060, face, DARK, lods, at=(x, chin - .0135), out=.0002)
            lamp = lambda r, w: [face(-.2100 + u, chin + v, w) for u, v in circle(r, 10)]
            Body().rings([lamp(.0010, .0012), lamp(.0019, .0006), lamp(.0021, 0.)]).fill(circle(.0010, 10, (-.2100, chin)), [], face, .0012).made(kit, "lamp", DARK, lods, wear=False)
        for x, r, top in ((.1350, .0135, -FRONT + TIP), (.2050, .0105, -FRONT + TIP + .0020)):
            high = abs(top)
            sides, zero = (48, 16, 8)[lv], -.0015 if lv < 2 else 0.
            ring = lambda q, w, fluted=False, x=x: [face(x + u * (1. - (.055 if fluted and k % 2 else 0.)), chin - .0020 + v * (1. - (.055 if fluted and k % 2 else 0.)), w) for k, (u, v) in enumerate(circle(q, sides))]
            if lv == 0: rows = [ring(r - .0022, high), ring(r - .0008, high - .0005), ring(r, high - .0018, True), ring(r, .0042, True), ring(r + .0009, .0038), ring(r + .0015, .0030), ring(r + .0015, zero)]
            else: rows = [ring(r, high), ring(r, .0036), ring(r + .0015, .0034), ring(r + .0015, zero)] if lv == 1 else [ring(r, high), ring(r + .0015, zero)]
            knob = Body().rings(rows)
            knob.mesh.faces.new([knob.mesh.verts.new(p) for p in rows[0]])
            knob.made(kit, "knob", BLACK, lods, TOUCHED, wear=False)
            if lv < 2: art.flat(("pale", "1"), face, (.0016, r * .72), (x, chin - .0020 + r * .46), high + .00015, span=(.04, .1, .1, .9))
        # ---- behind the joint: the second moulding, tapering to the neck
        side = s.back(0.)
        cut = lambda w, h, z, r, y: [side(u, v, y) for u, v in rounded(w, h, r, n, (0., z))]
        rows = [cut(.2860, .1960, .1770, .0100, .2280), cut(.2900, .2000, .1770, .0120, .2262), cut(.2900, .2000, .1770, .0120, .1920)]
        Body().rings(rows[:1] + rows[1:]).fill(rounded(.2860, .1960, .0100, n, (0., .1770)), [], side, .2280).made(kit, "neck housing", P, lods, None, own("tv back", 1), wear=False)
        rows = [cut(.3960, .2960, .1720, .0140, .1920), cut(.4020, .3020, .1720, .0160, .1890), cut(.5860, .4620, .2520, .0160, -.0660), cut(.5900, .4660, .2520, .0160, -.0690)]
        shell = Body().rings(rows).fill(rounded(.3960, .2960, .0140, n, (0., .1720)), [], side, .1920)
        shell.made(kit, "rear moulding", P, lods, None, own("tv back", 0))
        Body().rings([cut(.5800, .4560, .2520, .0120, -.0690), cut(.5800, .4560, .2520, .0120, -.0716)]).made(kit, "joint", DARK, lods, wear=False)
        rows = [cut(.5960, .4700, ZC, .0120, -.0710), cut(.6060, .4800, ZC, .0130, -.0730), cut(.6060, .4800, ZC, .0130, -.1960)]
        front = Body().rings(rows)
        front.fill(rounded(.5960, .4700, .0120, n, (0., ZC)), [], side, -.0710)
        front.made(kit, "front housing", P, lods, None, own("tv front", 1))
        # Slots in the flanks, where the heat leaves, and the screws that hold the two mouldings.
        if lv < 2:
            slots = Body()
            for way in (-1., 1.):
                for k in range(12):
                    y, z = -.1820 + .0085 * k, .3600
                    x = way * (.3030 + .0002)
                    quad = [Vector((x, y + a * .0017, z + b * .0420)) for a, b in ((-1., -1.), (1., -1.), (1., 1.), (-1., 1.))]
                    slots.mesh.faces.new([slots.mesh.verts.new(p) for p in (quad if way > 0. else quad[::-1])])
            slots.made(kit, "flank slots", DARK, lods, wear=False)
        # The aerial's socket on a plate, and the set's own label, both behind.
        block(kit, "socket plate", METAL, side, (.0900, .0500, .0016), .0020, .0005, max(few, 1), lods, (.0750, .1330), .2280)
        s.cable(kit, "aerial socket", CHROME, [side(.1000, .1400, .2290), side(.1000, .1400, BACK)], .0048, (10, 6, 4)[lv], lods)
        if lv == 0:
            for k in range(7): Body().fill([(u, .1070 + .0160 * k + v) for u, v in ((-.0300, -.0028), (-.1200 + .0000, -.0028), (-.1200, .0028), (-.0300, .0028))][::-1], [], side, .2282).made(kit, "rear slot", DARK, lods, wear=False)
        for x, y, h in ((-.2500, -.1700, .0160), (.2500, -.1700, .0160), (-.1700, .1500, .0260), (.1700, .1500, .0260)):
            pad = lambda r, z, x=x, y=y: [Vector((x + u, y + v, z)) for u, v in circle(r, (14, 8, 6)[lv])]
            Body().rings([pad(.0170, h), pad(.0170, .0014), pad(.0158, 0.)], close=True).made(kit, "foot", DARK, lods, wear=False)
        art.made(kit, "prints", PRINT, lods)
    s.fits(kit, data)


def build_CRTTV_Station(kit): set_(kit)


# ------------------------------------------------------------ the shelf
HINGE, OUT, PITCH = 2.3600, .0500, math.radians(20.)    # Unity's: the line the set tilts about, its distance from the wall, the slope
TRAY = (.5600, .4500)


def on_tray(x, u, v=0.):
    """A place on the shelf: u from the hinge into the room, v out of its upper side."""
    return Vector((x, -(OUT + u * math.cos(PITCH) + v * math.sin(PITCH)), HINGE - u * math.sin(PITCH) + v * math.cos(PITCH)))


def hexagon(kit, plane, at, size, high, lods, lv, washer=0.):
    """The head of a bolt, its edges broken, on a washer."""
    ring = lambda r, w, k=6: [plane(u, v, w) for u, v in circle(r, k, at)]
    base = .0014 if washer else 0.
    if washer and lv < 2: Body().rings([ring(washer, base, 14), ring(washer, 0., 14)]).fill(circle(washer, 14, at), [], plane, base).made(kit, "washer", CHROME, lods, wear=False)
    rows = [ring(size * .84, base + high), ring(size, base + high * .72), ring(size, 0.)] if lv == 0 else [ring(size, base + high), ring(size, 0.)]
    Body().rings(rows).fill(circle(size * (.84 if lv == 0 else 1.), 6, at), [], plane, base + high).made(kit, "bolt", CHROME, lods, wear=False)


def slab(kit, name, slot, plane, size, span, radius, at, lv, lods):
    """A small plate that is seen from both sides; span is where its two faces lie."""
    outline = lambda inset: rounded(size[0] - 2. * inset, size[1] - 2. * inset, max(radius - inset, 2e-5), (3, 1, 1)[lv], at)
    edge = .0005 if lv == 0 else 0.
    ring = lambda inset, w: [plane(u, v, w) for u, v in outline(inset)]
    rows = [ring(edge, span[1]), ring(0., span[1] - edge), ring(0., span[0] + edge), ring(edge, span[0])] if edge else [ring(0., span[1]), ring(0., span[0])]
    body = Body().rings(rows, close=True)
    body.mesh.faces.new([body.mesh.verts.new(p) for p in rows[0]])
    return body.made(kit, name, slot, lods, wear=False)


def sheet(kit, name, slot, points, x0, x1, thick, lods, wear=True):
    """Sheet steel bent along x: points is its upper side as places (u, v) on the tray."""
    rows = []
    for i, (u, v) in enumerate(points):
        a, b = points[max(i - 1, 0)], points[min(i + 1, len(points) - 1)]
        long = math.hypot(b[0] - a[0], b[1] - a[1])
        n = ((b[1] - a[1]) / long * thick, -(b[0] - a[0]) / long * thick)
        rows.append(((u, v), (u + n[0], v + n[1])))
    body = Body()
    made = [[body.mesh.verts.new(on_tray(x, *p)) for p in (up, low) for x in (x0, x1)] for up, low in rows]
    for a, b in zip(made, made[1:]):
        body.mesh.faces.new((a[0], a[1], b[1], b[0]))
        body.mesh.faces.new((a[2], b[2], b[3], a[3]))
        body.mesh.faces.new((a[0], b[0], b[2], a[2]))
        body.mesh.faces.new((a[1], a[3], b[3], b[1]))
    for row, way in ((made[0], 1), (made[-1], -1)): body.mesh.faces.new([row[0], row[2], row[3], row[1]][::way])
    bmesh.ops.recalc_face_normals(body.mesh, faces=body.mesh.faces[:])
    return body.made(kit, name, slot, lods, wear=wear)


def bracket(kit):
    use(kit)
    data = s.dress(kit, "Kit_TVWallBracket")
    for name in ("station", "budget", "setMountPitchDeg"): kit.meta[name] = data[name]
    STEEL = worn("Prop_SteelBlack")
    wall = s.front(0., 0., 2.3000)
    for lv, lods in ((0, "0"), (1, "1"), (2, "2")):
        few = max(lv, 1)
        # One sheet makes the wall plate and, turned forward at both ends, the cheeks that carry the hinge.
        block(kit, "wall plate", STEEL, wall, (.5480, .2000, .0050), .0040, .0010, lv, lods)
        for x in (-.1600, .1600):
            for z in (-.0700, .0700): hexagon(kit, lambda u, v, w=0.: wall(u, v, .0050 + w), (x, z), .0098, .0062, lods, lv, .0135)
        for way in (-1., 1.):
            line = [(-.0010, 2.2050), (-.0010, 2.3950), (-.0300, 2.3950), (-.0690, 2.3740), (-.0730, 2.3480), (-.0420, 2.2900)]
            outline = shape([(-y, z) for y, z in line][::-1] if way < 0. else line, .0060, (3, 1, 1)[lv])
            plane = s.right(.2745) if way > 0. else s.left(-.2745)
            body = Body().rings(s.bevel(plane, outline, .0008, 1) + [[plane(u, v, -.0044) for u, v in outline(0.)]], close=True)
            body.fill(lambda d: outline(.0008 + d), [], plane).made(kit, "cheek", STEEL, lods)
            outside = s.right(TRAY[0] / 2.) if way > 0. else s.left(-TRAY[0] / 2.)
            hexagon(kit, outside, (-OUT * way, HINGE), .0078, .0056, lods, lv, .0108)
        # The tray: a flat floor, a lip turned up in front, flanges turned down at the sides and behind.
        bend = lambda u0, v0, u1, v1, u2, v2: [(u0 + (u1 - u0) * 2. * t * (1. - t) + (u2 - u0) * t * t, v0 + (v1 - v0) * 2. * t * (1. - t) + (v2 - v0) * t * t) for t in ((0., .33, .67, 1.) if lv == 0 else (0., 1.) if lv == 2 else (0., .5, 1.))]
        floor_ = [(.0060, -.0200)] + bend(.0060, -.0050, .0060, 0., .0110, 0.) + bend(.4440, 0., .4490, 0., .4490, .0050) + [(.4490, .0250)]
        sheet(kit, "tray", STEEL, floor_, -TRAY[0] / 2. + .0030, TRAY[0] / 2. - .0030, .0026, lods)
        for way in (-1., 1.):
            # Each flange runs back as a round ear, and the pivot bolt goes through ear and cheek.
            line = [(.0600, -.0450), (.4440, -.0450), (.4500, -.0380), (.4500, .0006), (.0170, .0006), (.0130, .0130), (-.0130, .0130), (-.0130, -.0140), (.0060, -.0200)]
            at = lambda u, v, w=0., q=way: on_tray(q * (TRAY[0] / 2. - .0028 + w), u, v)
            outline = shape(line, [.0060, .0040, .0030, .0010, .0040, .0090, .0120, .0120, .0060], (4, 1, 1)[lv])(0.)
            flange = Body()
            rings = [[at(u, v, w) for u, v in outline][::int(-way)] for w in (.0028, 0.)]
            flange.rings(rings, close=True)
            flange.mesh.faces.new([flange.mesh.verts.new(p) for p in rings[0]])
            flange.made(kit, "tray flange", STEEL, lods)
        # Seen from below: two pressed beads that stiffen it, and the screws up into the set's feet.
        under = lambda u, v, w=0.: on_tray(u, v, -.0026 - w)
        if lv < 2:
            for x in (-.1200, .1200): block(kit, "bead", STEEL, under, (.0160, .3300, .0040), .0079, .0030, few, lods, (x, .2200))
        if lv == 0:
            for x in (-.1700, .1700): hexagon(kit, under, (x, .0950), .0062, .0040, lods, lv, .0125)
            for x in (-.2500, .2500): hexagon(kit, under, (x, .4100), .0062, .0040, lods, lv, .0125)
        # Struts: tube, its ends pressed flat and bolted.
        for x in (-.2000, .2000):
            a, b = Vector((x, -.0150, 2.2120)), on_tray(x, .3300, -.0160)
            along = (b - a).normalized()
            s.cable(kit, "strut", STEEL, [a + along * .0240, b - along * .0240], .0085, (14, 8, 5)[lv], lods)
            side = Vector((1., 0., 0.))
            up = side.cross(along).normalized()
            for p, way in ((a, 1.), (b, -1.)):
                paddle = lambda u, v, w=0., p=p, way=way: p + along * (u * way) + up * (v * way) + side * w
                slab(kit, "strut end", STEEL, paddle, (.0420, .0200), (-.0022, .0022), .0080, (.0100, 0.), lv, lods)
                hexagon(kit, lambda u, v, w=0., f=paddle: f(u, v, .0022 + w), (0., 0.), .0062, .0046, lods, lv)
            slab(kit, "strut tab", STEEL, lambda u, v, w=0.: on_tray(x - .0024 - w, .3300 - u, -.0026 - v), (.0320, .0260), (0., .0026), .0030, (0., .0130), lv, lods)
            slab(kit, "strut tab", STEEL, lambda u, v, w=0.: Vector((x - .0024 - w, -.0050 - v, 2.2120 - u)), (.0300, .0220), (0., .0026), .0030, (0., .0110), lv, lods)
        # The strap over the set: flat steel, down both sides to the flanges.
        path = [(-.2822, -.0180), (-.2822, -.0020), (-.2900, .0140), (-.3120, .0320), (-.3145, .0480), (-.3145, .4800), (-.3110, .5020), (-.2950, .5105), (-.2600, .5120)]
        path += [(-x, v) for x, v in path[::-1]]
        points = [on_tray(x, .3660, v) for x, v in path]
        strip(kit, "strap", STEEL, points if lv < 2 else points[::2] + points[-1:], .0200, .0020, lods, on_tray(0., 1.) - on_tray(0., 0.))
        for way in (-1., 1.):
            plane = lambda u, v, w=0., q=way: on_tray(q * (.2834 + w), .3660 - q * u, v)
            hexagon(kit, plane, (0., -.0100), .0064, .0046, lods, lv, .0100)
    s.fits(kit, data)


def build_TVWallBracket(kit): bracket(kit)


# ------------------------------------------------------------ the cords on the wall
def off_wall(x, high, out):
    """Unity's points of this model: along the wall, height, distance from it."""
    return Vector((-x, -out, high))


def cords(kit):
    use(kit)
    data = s.dress(kit, "Kit_TVCords")
    for name in ("station", "budget"): kit.meta[name] = data[name]
    B = worn("Prop_PlasticBlack")
    power = [(.15, 2.42, .14), (.14, 2.33, .11), (.12, 2.19, .012), (.10, 1.80, .007), (.06, 1.35, .006), (.00, .95, .034), (-.025, .90, .037), (-.04, .70, .012), (-.05, .42, .016), (-.05, .362, .0215), (-.05, .350, .0205)]
    aerial = [(.19, 2.40, .12), (.185, 2.30, .08), (.17, 2.185, .011), (.15, 1.75, .006), (.09, 1.25, .006), (.02, .945, .033), (-.02, .89, .036), (-.10, .66, .011), (-.163, .505, .024), (-.192, .408, .057), (-.200, .346, .079), (-.200, .310, .073), (-.200, .300, .056), (-.200, .300, .0415)]
    for lv, lods in ((0, "0"), (1, "1"), (2, "2")):
        steps = (6, 4, 2)[lv]
        line = s.curve([off_wall(*p) for p in power], steps)
        # Two cores side by side, as a flat cord has them.
        if lv < 2:
            for way in (-1., 1.): s.cable(kit, "power cord", B, [p + Vector((way * .0017, 0., 0.)) for p in line], .0019, (6, 4)[lv], lods)
        else: s.cable(kit, "power cord", B, line, .0030, 4, lods)
        s.cable(kit, "aerial cord", B, s.curve([off_wall(*p) for p in aerial], steps), .0030, (10, 6, 4)[lv], lods)
        # The plug in the upper half of the outlet: a moulded body that narrows to a ribbed sleeve.
        n = (4, 1, 1)[lv]
        front = lambda w, h, z, out, r: [Vector((.05 + u, -out, z + v)) for u, v in rounded(w, h, r, n)]
        rows = [front(.0190, .0240, .3190, .0268, .0050), front(.0232, .0288, .3190, .0250, .0066), front(.0258, .0320, .3190, .0205, .0070), front(.0262, .0326, .3190, .0074, .0070)]
        Body().rings(rows).fill([(u, v) for u, v in rounded(.0190, .0240, .0050, n)], [], lambda u, v, w=0.: Vector((.05 + u, -.0268, .3190 + v))).made(kit, "plug", B, lods, TOUCHED, wear=False)
        ring = lambda r, z: [Vector((.05 + u * 1.2, -.0190 + v, z)) for u, v in circle(r, (12, 8, 5)[lv])]
        sleeve = [(.0036, .3600), (.0042, .3592)] + [(r, .3592 - .0030 * k - o) for k in range(1, 6) for r, o in ((.0042 + .0003 * k, -.0006), (.0052 + .0003 * k, .0002), (.0052 + .0003 * k, .0014))] + [(.0066, .3330)] if lv == 0 else [(.0038, .3596), (.0066, .3330)]
        Body().rings([ring(r, z) for r, z in sleeve]).made(kit, "plug sleeve", B, lods, wear=False)
        # The aerial's connector: a crimped sleeve and a hexagonal nut on the jack.
        on, at = Vector((0., 1., 0.)), off_wall(-.20, .300, .0425)
        a, b = Vector((1., 0., 0.)), Vector((1., 0., 0.)).cross(on).normalized()
        turn = lambda r, d, k: [at + on * d + (a * math.cos(q) + b * math.sin(q)) * r for q in (2. * math.pi * i / k for i in range(k))]
        for rows, k in (([(.0034, 0.), (.0040, .0006), (.0040, .0122)], (12, 8, 5)[lv]), ([(.0054, .0120), (.0062, .0126), (.0062, .0214), (.0054, .0220)], 6)):
            body = Body().rings([turn(r, d, k) for r, d in rows][::-1], close=True)
            body.mesh.faces.new([body.mesh.verts.new(p) for p in turn(*rows[-1], k)])
            bmesh.ops.recalc_face_normals(body.mesh, faces=body.mesh.faces[:])
            body.made(kit, "aerial connector", CHROME, lods, wear=False)
        # Clips with a nail, where the two run together.
        if lv < 2:
            for high in (2.02, 1.62, 1.18):
                def spot(points):
                    for p, q in zip(points, points[1:]):
                        if p[1] >= high >= q[1]:
                            t_ = (p[1] - high) / (p[1] - q[1])
                            return p[0] + (q[0] - p[0]) * t_, p[2] + (q[2] - p[2]) * t_
                x, out = spot(power)
                block(kit, "cord clip", B, s.front(0., -x, high), (.0110, .0070, out + .0030), .0030, .0010, max(lv, 1), lods)
                if lv == 0: screw(kit, s.front(-(out + .0030) * .55, -x - .0075, high), (0., 0.), .0022, lods, CHROME, high=.0008)
    s.fits(kit, data)


def build_TVCords(kit): cords(kit)
