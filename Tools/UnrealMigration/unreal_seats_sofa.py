"""The sofa and the club chair of the hall for the Unreal build only, as department stores sold them about 1985: a hardwood frame with arms that
roll outward, covers that are pulled over it and tacked, a cord in every seam, and loose cushions with a border, which people have sat flat.

Unity's sizes, collision, anchors, stands and heaps stay (Tools/Blender/frontrooms_kit/assets/{sofa3,club_chair}.py).
Blender axes: a person sits facing -y, z up, the origin on the floor.
"""
import math

import bmesh
from mathutils import Euler, Matrix, Vector

import kitlib
import unreal_shapes as s
from unreal_seats_cloth import Skin, along, cord, crease, folds, from_rim, net, pad, rough, solid, turned, use
from unreal_shapes import tell
from unreal_wear import REACH, own, worn

MODELS = {"sofa3": ("Kit_Sofa3", "A"), "club_chair": ("Kit_ClubChair", "AB")}
SMOOTH_ANGLE, REFINE = 52., False
VARIANTS = {"Kit_Sofa3": {"Kit_Sofa3_Floral": {"Prop_FabricBeige_Worn": "Prop_FabricFloral_Worn"}, "Kit_Sofa3_Charcoal": {"Prop_FabricBeige_Worn": "Prop_FabricCharcoal_Worn"}},
            "Kit_ClubChair": {"Kit_ClubChair_Oatmeal": {"Prop_FabricTeal_Worn": "Prop_FabricBeige_Worn"}}}


def square(w, h, r, cells, ear=0., bow=(0., 0.), arc=2):
    """The outline of a sewn cover as a function of how far in: points thick at the corners, which stand out like ears; 4 x cells points."""
    straight = cells - 2 * arc

    def line(inset=0.):
        hw, hh, q = w / 2. - inset, h / 2. - inset, max(.0015, r - inset * .55)
        out = []
        for k, (sx, sy) in enumerate(((-1, -1), (1, -1), (1, 1), (-1, 1))):
            first = math.radians(180. + 90. * k)
            cx, cy = sx * (hw - q), sy * (hh - q)
            bend = lambda t: Vector((cx + q * math.cos(first + math.pi / 2. * t), cy + q * math.sin(first + math.pi / 2. * t)))
            out += [bend(.5 + .5 * i / arc) for i in range(arc + 1)]
            nx, ny = ((1, -1), (1, 1), (-1, 1), (-1, -1))[k]
            second = math.radians(180. + 90. * ((k + 1) % 4))
            end = Vector((nx * (hw - q) + q * math.cos(second), ny * (hh - q) + q * math.sin(second)))
            a = out[-1]
            out += [a.lerp(end, i / straight) for i in range(1, straight)]
            out += [Vector((nx * (hw - q) + q * math.cos(second + math.pi / 4. * i / arc), ny * (hh - q) + q * math.sin(second + math.pi / 4. * i / arc))) for i in range(arc)]
        shape = []
        for p in out:
            u, v = p.x / (w / 2.), p.y / (h / 2.)
            at = (abs(u) * abs(v)) ** 7
            shape.append(Vector((p.x + math.copysign(ear * at + bow[0] * (1. - v * v) * abs(u), u), p.y + math.copysign(ear * at + bow[1] * (1. - u * u) * abs(v), v))))
        return shape
    return line


def cushion(kit, name, cloth, place, size, seed, lv, lods, number, sat=(), crown=.032, gathers=(), lumps=.0035, ear=.007, slack=.006, plump=.010, roll=None, rear=False, corner=.024):
    """A loose cushion: two faces, a border between them, a cord in both seams. place(u, v, w), w from the lower seam up.
    sat: (u, v, wide, long, deep), where somebody sat. gathers: folds besides those at the corners."""
    w, d, h = size
    cells = (16, 9)[lv]
    line = square(w, d, corner, cells, ear, (-.003, -.003), (2 if corner < .04 else 3, 1)[lv])
    lines = list(gathers)
    if lv == 0:
        for k, (x, y) in enumerate(((-1, -1), (1, -1), (1, 1), (-1, 1))):
            # The cloth hangs between a corner and the hollow.
            way = math.degrees(math.atan2(y * d, x * w))
            lines += folds(seed * 10 + k, 3, tuple(sorted((x * w * .30, x * w * .38))[:1]) + (min(y * d * .28, y * d * .38),) + (max(x * w * .30, x * w * .38), max(y * d * .28, y * d * .38)), (.14, .28), (.015, .024), (.0050, .0110), (way - 16., way + 16.))

    def height(u, v, e):
        # It rises from both directions at once, so that no ridge runs into a corner.
        rise = lambda a: 1. - (1. - min(1., max(0., a) / .125)) ** 2.3
        out = h + crown * rise(w / 2. - abs(u)) * rise(d / 2. - abs(v)) * min(1., e / .010)
        for a, b, wide, long_, deep in sat: out -= deep * math.exp(-((u - a) / wide) ** 2 - ((v - b) / long_) ** 2) * min(1., e / .05)
        if lv == 0: out += lumps * rough(u, v, 8., seed) * min(1., e / .06) - crease(u, v, lines) * min(1., e / .03)
        return out

    side = [(.012, -.004, (REACH, REACH)), (.0012, .0015, (REACH, 0.))] + [(-plump * math.sin(math.pi * t) * (1. - .35 * t), h * t, None) for t in ((.10, .28, .50, .72, .90) if lv == 0 else (.5,))] + [(.0010, h, (REACH, 0.))]
    # The border is slack: it folds lengthwise and bulges by turns.
    def put(u, v, z):
        t = z / h
        if 0. < t < 1. and lv == 0:
            k = slack * math.sin(math.pi * t) * (rough(u * 1.7, v * 1.7, 7., seed + 3.) + .8 * math.sin(t * 2. * math.pi + 5. * rough(u, v, 5., seed + 6.)) * .6)
            n = Vector((u / w if abs(u / w) > abs(v / d) else 0., v / d if abs(v / d) >= abs(u / w) else 0.)).normalized()
            u, v = u + n.x * k, v + n.y * k
        # Both seams run up and down a little.
        z += (.0045 * rough(u * 1.3, v * 1.3, 4., seed + 8.) if lv == 0 else 0.) * max(0., min(1., t))
        if roll: u, v, z = roll(u, v, z)
        return place(u, v, z)

    pad(kit, name, cloth, put, line, side, ((.0055, .013, .028, .052), (.014, .045))[lv], height, cells, lods, number=number, pucker=(.0026, 0.)[lv], seed=seed)
    out = (place(0., 0., 1.) - place(0., 0., 0.)).normalized()
    if rear:
        # The face that leans on the frame.
        back = Skin()
        flat_ = square(w, d, corner, 9 if lv == 0 else 5, ear, (-.003, -.003), 1)(.010)
        rows = [[back.point(put(p.x, p.y, -.003 - .017 * (1. - (1. - min(from_rim(p, flat_) / .10, 1.)) ** 2))) for p in row] for row in net(flat_, 9 if lv == 0 else 5)]
        for a, b in zip(rows, rows[1:]): back.band(a, b, closed=False)
        back.made(kit, name + " rear", cloth, lods, number=number, turn=True)
    for z, k in ((h + .0012, 1), (.0006, 2))[:2 if lv == 0 else 1]:
        cord(kit, name + " cord", cloth, [put(p.x, p.y, z) for p in line(-.0014)], .0046, (4, 3)[lv], out, lods, number)


def cover(kit, name, cloth, rows, lods, number=None, turn=False, closed=False):
    """A sheet of cloth from rows of (point, wear or None)."""
    skin = Skin()
    made = [[skin.point(p, *(wear or (REACH, REACH))) for p, wear in row] for row in rows]
    for a, b in zip(made, made[1:]): skin.band(a, b, closed=closed)
    return skin.made(kit, name, cloth, lods, number=number, turn=turn)


def seam(kit, name, cloth, points, radius, sides, lods, number=None):
    """A cord along an open seam."""
    obj = s.cable(kit, name, cloth, points, lambda t: radius * (1. + .10 * rough(t, .3, 23., radius * 999.)), sides, lods)
    if number is not None: obj["fr_number"] = number
    return obj


def outward(obj, test):
    """Turns a sheet so that it looks the way test(face middle) points."""
    mesh = bmesh.new()
    mesh.from_mesh(obj.data)
    mesh.normal_update()
    if sum(f.normal.dot(test(f.calc_center_median())) * f.calc_area() for f in mesh.faces) < 0.: bmesh.ops.reverse_faces(mesh, faces=mesh.faces[:])
    mesh.to_mesh(obj.data)
    mesh.free()
    return obj


def arm(kit, cloth, side, lv, lods, x0, x1, high, front, rear_, low, seed):
    """An arm that rolls outward: one cover from the deck up, over the roll and into the tuck; a panel outside; a panel in front with a cord round it."""
    rx, rz = (x1 - x0) / 2., .084
    cx, cz = (x0 + x1) / 2., high - rz
    steps, count = (15, 7)[lv], (21, 8)[lv]
    arc = [(cx + rx * math.cos(math.radians(a)), cz + rz * math.sin(math.radians(a))) for a in (180. - 228. * k / steps for k in range(steps + 1))]
    tuck = (arc[-1][0] - .0105, arc[-1][1] - .0070)
    inner = [(x0 + .006, low + .002), (x0 + .004, .262), (x0 + .002, .36), (x0 - .002, .44), (x0 - .001, .51)] if lv == 0 else [(x0 + .005, low + .002), (x0 - .002, .44)]
    face = inner + arc + [tuck, (tuck[0] - .0260, tuck[1] + .0120)]
    lines = folds(seed, 9, (front + .05, .10, front + .62, .42), (.10, .24), (.013, .022), (.0022, .0048), (70., 110.)) if lv == 0 else []
    length = [0.]
    for a, b in zip(face, face[1:]): length.append(length[-1] + math.dist(a, b))
    normals = []
    for i in range(len(face)):
        a, b = face[max(0, i - 1)], face[min(len(face) - 1, i + 1)]
        d = math.dist(a, b)
        normals.append(((a[1] - b[1]) / d, (b[0] - a[0]) / d))

    def at(i, y, inset):
        (x, z), (nx, nz) = face[i], normals[i]
        k = inset
        if lv == 0 and i:
            # Elbows pressed the top flat; the cloth is loose over the roll.
            k += .0090 * math.exp(-((y - front - .25) / .17) ** 2) * max(0., nz) ** 2 + .0040 * math.exp(-((y - front - .05) / .05) ** 2) * max(0., nz) ** 2
            k += crease(y, length[i], lines) + .0030 * rough(y, length[i], 9., seed)
        return Vector((side * (x - nx * k), y, z - nz * k))

    ends = ((front, .0170), (front + .0035, .0085), (front + .011, .0028), (front + .024, 0.)) if lv == 0 else ((front, .015), (front + .020, 0.))
    span = [(front + .024 + (rear_ - .020 - front - .024) * k / count, 0.) for k in range(1, count)] + [(rear_ - .012, .002), (rear_, .014)]
    rows = []
    for y, inset in list(ends) + span:
        rows.append([(at(i, y, inset), (.0015 if normals[i][1] > .5 and y < front + .2 and lv == 0 else REACH, 0. if i >= len(face) - 2 else .0012 if i == len(face) - 3 else REACH)) for i in range(len(face))])
    obj = cover(kit, "arm cover", cloth, rows, lods, own("arm", side))
    outward(obj, lambda p: Vector((p.x - side * cx, 0., p.z - cz)) if p.z > cz - .05 else Vector((-side, 0., 0.)))
    # Outside: a flat panel that is tacked below the roll and under the frame.
    w0, rows, tall = tuck[0] + .0015, [], (7, 2)[lv]
    wide = [front + .0005, front + .004, front + .014] + [front + .014 + (rear_ - front - .018) * k / (14, 5)[lv] for k in range(1, (14, 5)[lv])] + [rear_ - .004, rear_]
    dents = folds(seed + 5, 6, (front + .1, .16, rear_ - .1, .42), (.12, .3), (.02, .035), (.0016, .0034), (70., 110.)) if lv == 0 else []
    for y in wide:
        row = []
        edge = .0185 if y == front + .0005 else .010 if y == rear_ else .0060 if y == front + .004 else .0035 if y in (front + .004, rear_ - .004) else 0.
        for k in range(tall + 1):
            z = low + (tuck[1] + .004 - low) * k / tall
            t = k / tall
            x = w0 + .0035 * math.sin(math.pi * t) + .006 * (1. - t) - edge + (.0028 * rough(y, z, 6., seed + 2.) - crease(y, z, dents)) * math.sin(math.pi * min(1., t + .08)) * (lv == 0)
            row.append((Vector((side * (x if k < tall else min(x, tuck[0] - .0060)), y, z + (.0030 if k == tall else 0.))), (REACH, .0004) if k == tall else None))
        rows.append(row)
    outward(cover(kit, "arm outside", cloth, rows, lods, own("arm out", side)), lambda p: Vector((side, 0., 0.)))
    if lv == 0: seam(kit, "arm cord", cloth, [Vector((side * (tuck[0] + .0045), front + .012 + (rear_ - front - .016) * k / 24., tuck[1] + .0015 + .0012 * rough(k * .1, seed, 3.))) for k in range(25)], .0042, 5, lods, own("arm", side))
    # In front: a board covered with cloth, sewn in with a cord, a little plump.
    rim = [(x - nx * .0170, z - nz * .0170) for (x, z), (nx, nz) in zip(face[2 if lv == 0 else 1:-2], normals[2 if lv == 0 else 1:-2])]
    rim = [(x0 + .0200, low + .002)] + [(x0 + .0190, z) for z in ((.20, .30) if lv == 0 else ())] + rim + [(tuck[0] - .014, tuck[1] - .004)] + [(tuck[0] - .0125, z) for z in ((.40, .30, .20) if lv == 0 else ())] + [(tuck[0] - .0110, low + .002)]
    skin, loops = Skin(), []
    spine = lambda z: (cx if z > cz else cx + (.5 * (x0 + tuck[0]) - cx) * min(1., (cz - z) / .07), min(z, cz + .02))
    for share, y in ((0., front + .0020), (.10, front - .0015), (.35, front - .0055), (.72, front - .0075)) if lv == 0 else ((0., front), (.5, front - .006)):
        loops.append([skin.point((side * (x + (spine(z)[0] - x) * share), y - (.0016 * rough(x, z, 14., seed) if share and lv == 0 else 0.), z + (max(low + .002, min(z, cz + .03)) - z) * share * .9), REACH, 0. if not share else REACH) for x, z in rim])
    for a, b in zip(loops, loops[1:]): skin.band(a, b)
    last = loops[-1]
    for i in range(len(rim) // 2): skin.face(last[i], last[i + 1], last[len(rim) - 2 - i] if len(rim) - 2 - i > i + 1 else last[i + 1], last[len(rim) - 1 - i])
    outward(skin.made(kit, "arm panel", cloth, lods, number=own("arm panel", side)), lambda p: Vector((0., -1., 0.)))
    seam(kit, "panel cord", cloth, [Vector((side * x, front - .0012, z)) for x, z in rim], .0047, (6, 3)[lv], lods, own("arm", side))
    # Behind: closed below the outside back's edge.
    back_loop = [at(i, rear_ - .0005, .014) for i in range(len(face) - 1)] + [Vector((side * (tuck[0] - .0085), rear_ - .0005, tuck[1] + .0070)), *([Vector((side * (w0 - .0035), rear_ - .0005, low + (tuck[1] + .004 - low) * .5))] if lv else []), Vector((side * (w0 - .004), rear_ - .0005, low)), Vector((side * (x0 + .02), rear_ - .0005, low))]
    shut = Skin()
    shut.face(*[shut.point(p) for p in back_loop])
    outward(shut.made(kit, "arm end", cloth, lods, number=own("arm out", side)), lambda p: Vector((0., 1., 0.)))
    if lv == 0:
        over = [at(i, rear_ - .0015, .0125) for i in range(3, len(face) - 1)] + [Vector((side * (w0 - .0045 + .0060 * f), rear_ - .0015, tuck[1] - (tuck[1] - low) * f)) for f in (.12, .4, .7, 1.)]
        seam(kit, "arm cord", cloth, over, .0040, 5, lods, own("arm", side))


def foot(kit, x, y, high, lv, lods, number):
    wood = worn("Prop_WoodDark")
    profile = [(.0150, 0.), (.0172, .0012), (.0262, .034), (.0285, .044), (.0268, .0502), (.0235, .0525), (.0238, .0556), (.0315, .0585), (.0320, high)]
    if lv: profile = [(.0165, 0.), (.0280, .042), (.0310, .060), (.0310, high)]
    turned(kit, "foot", wood, profile, (14, 7)[lv], Matrix.Translation((x, y, 0.)), lods, number=number, wear=False, close=(True, False))
    if lv == 0: turned(kit, "foot nail", "Prop_Chrome", [(.0090, -.0000), (.0100, .0012), (.0100, .0030)], 12, Matrix.Translation((x, y, .0000)), lods, wear=False, close=(True, False))


def below(kit, x0, x1, y0, y1, z, lv, lods, seed, half=None):
    """The black gauze under a seat: tacked along the frame, hanging between."""
    m, n = ((16, 8), (4, 2))[lv] if x1 - x0 > 1.2 else ((9, 9), (2, 8))[lv]
    rows = []
    for j in range(n + 1):
        row = []
        for i in range(m + 1):
            # Where the edge bends, towards the back, the rows lie closer.
            u, v = i / m, j / n if half is None else 1. - (1. - j / n) ** 2.2
            sag = .0200 * (4. * u * (1. - u)) ** .6 * (4. * v * (1. - v)) ** .6 * (1. + .8 * rough(u * (x1 - x0), v, 5., seed))
            y = y0 + (y1 - y0) * v
            x = x0 + (x1 - x0) * u if half is None else half(y) * (2. * u - 1.)
            row.append((Vector((x, y, z - sag * (lv == 0))), None))
        rows.append(row)
    outward(cover(kit, "gauze", worn("Prop_FabricChair"), rows, lods), lambda p: Vector((0., 0., -1.)))


def panel(kit, name, cloth, a, b, out, lines, seed, lods, lv, cells, number=None, puff=.004, top=None):
    """Cloth that is tacked along its rim: a (right low), b (left high); out: where it looks. It swells in the middle and has lines where it was pulled."""
    m, n = cells
    across = m if isinstance(m, list) else [a[0] + (b[0] - a[0]) * i / m for i in range(m + 1)]
    rows = []
    for j in range(n + 1):
        row = []
        for x in across:
            u, v = (x - a[0]) / (b[0] - a[0]), j / n
            z = a[1] + (b[1] - a[1]) * v
            if top: z = a[1] + (top(x) - a[1]) * v
            rim = min(u, 1. - u) * abs(b[0] - a[0]), min(v, 1. - v) * abs(b[1] - a[1])
            free = max(0., min(1., min(rim) / .05))
            lift = puff * free ** .5
            if lv == 0: lift += (.0030 * rough(x, z, 5., seed) - crease(x, z, lines)) * free + .0011 * math.sin(x * 2. * math.pi / .045 + 3. * rough(x, 0., 3., seed)) * math.exp(-rim[1] / .035) * min(1., rim[1] / .004)
            row.append((Vector((x, out(lift), z)), None if min(rim) > .004 else (REACH, .0010)))
        rows.append(row)
    way = Vector((0., out(1.) - out(0.), 0.))
    return outward(cover(kit, name, cloth, rows, lods, number), lambda p: way)


# ---------------------------------------------------------------- the sofa
def build_Sofa3(kit):
    use(kit)
    kitlib.register_slot("Prop_Chrome", (.8, .8, .8), .12)
    data = s.dress(kit, "Kit_Sofa3")
    for name in ("Prop_FabricFloral", "Prop_FabricCharcoal"): worn(name)
    cloth, wood = worn("Prop_FabricBeige"), worn("Prop_WoodDark")
    front, rear_, low, deck = -.430, .4440, .1120, .300
    for lv in (0, 1):
        lods = str(lv)
        for side in (-1, 1): arm(kit, cloth, side, lv, lods, .804, .9985, .6450, front, rear_, low, 3 + side)
        # The deck below the cushions, and the border in front with the seam of the deck's cloth.
        deck_ = Skin()
        q = [deck_.point((x, y, deck - .002)) for x, y in ((-.82, front + .005), (.82, front + .005), (.82, .32), (-.82, .32))]
        deck_.face(*q)
        deck_.made(kit, "deck", cloth, lods)
        pulls = folds(21, 12, (-.75, .15, .75, .26), (.06, .14), (.014, .024), (.0014, .0032), (75., 105.)) if lv == 0 else []
        panel(kit, "front border", cloth, (-.8130, low), (.8130, .2480), lambda w: front + .006 - w, pulls, 5., lods, lv, ((48, 6), (10, 2))[lv], own("border", 0), .0060)
        panel(kit, "front lip", cloth, (-.8130, .2480), (.8130, deck - .002), lambda w: front + .006 - w, [], 7., lods, lv, ((40, 4), (10, 1))[lv], own("border", 1), .0075)
        if lv == 0: seam(kit, "border cord", cloth, [Vector((-.806 + 1.612 * k / 40., front + .0035, .2480 + .0022 * rough(k * .11, 0., 2.))) for k in range(41)], .0045, 5, lods, own("border", 0))
        # The back: a round top rail under one cover, falling to the arms at its ends, and a panel behind.
        drop = lambda x: 0. if abs(x) < .700 else max(0., abs(x) - .7995) * .5 + .110 * (1. - math.sqrt(max(0., 1. - ((min(abs(x), .7995) - .700) / .100) ** 2)))
        stations = [x / 17. * .700 for x in range(-17, 18)] if lv == 0 else [-.700, -.35, 0., .35, .700]
        more = [.700 + .100 * math.sin(math.radians(a)) for a in ((18., 36., 54., 72., 90.) if lv == 0 else (45., 90.))] + [.835]
        stations = [-x for x in more[::-1]] + stations + more
        thick, rows = (rear_ - .006 - .310) / 2., []
        lines = folds(31, 12, (-.7, .05, .7, .22), (.07, .15), (.014, .024), (.0016, .0036), (70., 110.)) if lv == 0 else []
        bends = (10, 4)[lv]
        for x in stations:
            top = .7360 - drop(x) - (.0045 * (1. - math.cos(x * 2. * math.pi / .52)) * .5 if lv == 0 and abs(x) < .7 else 0.)
            row = [(Vector((x, .310, .300)), None)]
            for k in range(bends + 1):
                a = math.radians(180. - 168. * k / bends)
                loose = (.0026 * rough(x, a * .1, 7., 9.) - crease(x, .05 + .2 * k / bends, lines)) if lv == 0 else 0.
                row.append((Vector((x, .310 + thick + (thick + loose) * math.cos(a), top - thick + (thick + loose) * math.sin(a))), (REACH, .0008) if k == bends else None))
            rows.append(row)
        outward(cover(kit, "back cover", cloth, rows, lods, own("back", 0)), lambda p: Vector((0., 0., 1.)))
        rim = lambda x: .7360 - drop(x) - thick + thick * math.sin(math.radians(12.)) + .003
        y_rear = .310 + thick + thick * math.cos(math.radians(12.))
        pulls = folds(41, 16, (-.85, .2, .85, .6), (.16, .40), (.024, .045), (.0022, .0050), (78., 102.)) if lv == 0 else []
        edge_z = rim
        panel(kit, "outside back", cloth, (-.8120, low), (.8120, .60), lambda w: y_rear - .0010 + w, pulls, 11., lods, lv, (([x for x in stations if abs(x) < .8005] and [-.8120] + [x for x in stations if abs(x) < .8005] + [.8120], 10), ([-.8120] + [x for x in stations if abs(x) < .8005] + [.8120], 2))[lv], own("back", 1), .0060, edge_z)
        if lv == 0:
            line = [Vector((x, y_rear + .0035, rim(x) + .001)) for x in stations if abs(x) < .8005]
            seam(kit, "back cord", cloth, line, .0045, 5, lods, own("back", 0))
            for side in (-1, 1): seam(kit, "back cord", cloth, [Vector((side * .8100, y_rear + .003, low + (rim(.8100) - low) * k / 14.)) for k in range(15)], .0042, 5, lods, own("back", 0))
        # Show wood below, mitred at the corners, and six feet.
        rail = low + .003 - .073
        for name, size, at in (("base rail", (1.9200, .0220, rail), (0., front + .0160, .073 + rail / 2.)), ("base rail", (1.9200, .0180, rail), (0., rear_ - .0175, .073 + rail / 2.)),
                               ("base rail", (.0240, rear_ - front - .0535, rail), (.9480, (front + rear_) / 2. + .0002, .073 + rail / 2.)), ("base rail", (.0240, rear_ - front - .0535, rail), (-.9480, (front + rear_) / 2. + .0002, .073 + rail / 2.))):
            obj = tell(kit.box(size, at, wood, bevel=(.0045, 0.)[lv], segments=(3, 0)[lv], name=name), lods, None, None, lv == 0)
            obj["fr_grain"] = "x" if size[0] > .5 else "y"
        k = 0
        for x in (-.885, 0., .885):
            for y in (-.385, .385):
                foot(kit, x, y if x else y * .96, .076, lv, lods, own("foot", k))
                k += 1
        below(kit, -.940, .940, front + .022, rear_ - .024, .0790, lv, lods, 4.)
        # Cushions. The left one was sat on most, the middle one least.
        for k, (x, turn, lean, sat) in enumerate(((-.5320, .5, -.9, ((-.085, -.055, .105, .165, .030), (.080, -.045, .105, .165, .027), (0., .02, .17, .16, .012))),
                                                  (0., -.35, .3, ((-.075, -.03, .105, .16, .015), (.09, -.04, .105, .16, .016))),
                                                  (.5320, .7, .8, ((-.07, -.07, .105, .165, .024), (.095, -.05, .11, .165, .022), (.01, .0, .17, .17, .009))))):
            m = Matrix.Translation((x, -.1430, deck - .001)) @ Euler((0., math.radians(lean), math.radians(turn))).to_matrix().to_4x4()
            droop = lambda u, v, z, k=k: (u, v - .0070 * max(0., min(1., z / .13)) * max(0., -v / .29), z - (.026, .009, .019)[k] * (.35 + .65 * max(0., 1. - (u / .26) ** 2)) * max(0., min(1., z / .13)) * max(0., (-v - .12) / .17) ** 2)
            cushion(kit, "seat cushion", cloth, lambda u, v, z, m=m: m @ Vector((u, v, z)), (.5230, .5680, .1350), 2 + k, lv, lods, own("seat cushion", k), sat, (.033, .036, .034)[k],
                    folds(60 + k, 4, (-.12, -.16, .12, .12), (.12, .24), (.017, .026), (.0036, .0075), (60., 120.)) if lv == 0 else (), roll=droop)
        for k, (x, rake, turn, hang) in enumerate(((-.5280, 13.4, 1.3, .032), (0., 11.2, -.7, .020), (.5290, 14.2, -1.2, .027))):
            m = Matrix.Translation((x, .2960, .3215)) @ Euler((math.radians(90. - rake), 0., 0.)).to_matrix().to_4x4() @ Matrix.Rotation(math.radians(turn), 4, "Z")
            # It slumped: thick below, soft above, its upper edge hangs between the corners.
            def slump(u, v, z, hang=hang, k=k):
                t = (v + .235) / .470
                z = z * (1.10 - .22 * t) + .012 * math.sin(math.pi * min(1., t * 1.1))
                v -= hang * max(0., t - .25) * (1. - (u / .262) ** 2) * (1.15 - .3 * z / .15) + (.014 * (1. - t) * max(0., z / .13) if t < .3 else 0.)
                return u * (1. + .018 * (1. - t)), v, z
            cushion(kit, "back cushion", cloth, lambda u, v, z, m=m: m @ Vector((u, v + .2400, z - .004)), (.5080, .4640, .1180), 12 + k, lv, lods, own("back cushion", k),
                    ((.0, -.03, .17, .10, (.016, .009, .014)[k]), (.0, .10, .15, .07, .006)), .046,
                    (folds(70 + k, 3, (-.10, -.06, .10, .06), (.22, .38), (.020, .030), (.0060, .0110), (-14., 14.)) + folds(80 + k, 4, (-.18, -.18, .18, -.08), (.08, .16), (.016, .024), (.003, .006), (55., 125.))) if lv == 0 else (), lumps=.0060, ear=.010, roll=slump, rear=True)
    for part in kit.parts:
        if "base rail" in part.name or "foot" in part.name: part["fr_stands"] = True
    s.fits(kit, data)


# ---------------------------------------------------------------- the club chair
def club(kit, form):
    """Arms and back are one roll that rises behind the sitter; below it the outside is one sheet with a seam at either corner."""
    use(kit)
    kitlib.register_slot("Prop_Chrome", (.8, .8, .8), .12)
    data = s.dress(kit, "Kit_ClubChair")
    worn("Prop_FabricBeige")
    cloth, wood, shift = worn("Prop_FabricTeal"), worn("Prop_WoodDark"), "AB".index(form)
    front, low, deck, X, Y = -.4030, .0790, .2950, .3360, .3500
    for lv in (0, 1):
        lods = str(lv)
        # The middle line of the roll in plan, from the right arm's front round the back to the left one's.
        straight, turn = (9, 3)[lv], (17, 6)[lv]
        smooth = lambda t: t * t * (3. - 2. * t)
        half = [(Vector((X, front + (.040 - front) * k / straight)), Vector((1., 0.)), 0.) for k in range(straight)]
        bend = [Vector(((X - .030) * max(0., math.cos(a)) ** .66 + .030, .040 + (Y - .040) * max(0., math.sin(a)) ** .66)) for a in (math.pi / 2. * k / 400. for k in range(401))]
        for k, p in enumerate(along(bend, [k / turn for k in range(turn + 1)])):
            # The way out is square to the line on either side of the place.
            i = min(range(len(bend)), key=lambda i: (bend[i] - p).length_squared)
            ahead = (bend[min(400, i + 6)] - bend[max(0, i - 6)]).normalized()
            half.append((p, Vector((1., 0.)) if k == 0 else Vector((0., 1.)) if k == turn else Vector((ahead.y, -ahead.x)), k / turn))
        path = half + [(Vector((0., Y)), Vector((0., 1.)), 1.)] + [(Vector((-p.x, p.y)), Vector((-n.x, n.y)), t) for p, n, t in half[::-1]]
        run = [0.]
        for (a, _, _), (b, _, _) in zip(path, path[1:]): run.append(run[-1] + (b - a).length)
        # It rises evenly along the line, from behind the elbow until the back's middle third.
        begins, ends_ = run[straight] - .080, run[straight + turn] - .060
        highs = [.6200 + .2000 * smooth(max(0., min(1., (min(r, run[-1] - r) - begins) / (ends_ - begins)))) + .0025 * max(0., 1. - (abs(p.x) / .22) ** 2) * (p.y > Y - .01) for r, (p, _, _) in zip(run, path)]
        def high(p): return highs[min(range(len(path)), key=lambda i: (path[i][0] - p).length_squared)]
        wide = lambda t: .0865 - .0140 * smooth(t)
        steps = (14, 6)[lv]
        def section(p, t):
            hw, h = wide(t), high(p)
            rz = .076
            arc = [(hw * math.cos(math.radians(a)), h - rz + rz * math.sin(math.radians(a))) for a in (180. - 222. * k / steps for k in range(steps + 1))]
            inner = [(-hw + .004, low + .004), (-hw + .003, deck - .01), (-hw, deck + .07), (-hw - .001, .5 * (deck + .07 + h - rz)), ] if lv == 0 else [(-hw + .004, low + .004), (-hw, deck + .07)]
            tuck = (arc[-1][0] - .0100, arc[-1][1] - .0065)
            return inner + arc + [tuck, (tuck[0] - .0240, tuck[1] + .0110)], tuck
        lines = folds(90 + shift, 16, (.25, .18, run[-1] - .25, .48), (.12, .26), (.015, .026), (.0028, .0062), (72., 108.)) if lv == 0 else []
        rows, tucks = [], []
        seam_at = run[min(range(len(path)), key=lambda i: (path[i][0] - Vector((.292, .262))).length_squared)]
        for (p, n, t), length in zip(path, run):
            face, tuck = section(p, t)
            tucks.append((p, n, tuck, t))
            far = [0.]
            for a, b in zip(face, face[1:]): far.append(far[-1] + math.dist(a, b))
            row, norms = [], []
            for i in range(len(face)):
                a, b = face[max(0, i - 1)], face[min(len(face) - 1, i + 1)]
                d = math.dist(a, b)
                norms.append(((a[1] - b[1]) / d, (b[0] - a[0]) / d))
            # Near the front the cover turns in towards the panel.
            end = min(length, run[-1] - length)
            for i, ((o, z), (no, nz)) in enumerate(zip(face, norms)):
                k = 0.
                if lv == 0 and i:
                    k += crease(length, far[i], lines) + .0034 * rough(length, far[i], 8., 5. + shift)
                    k += .0080 * math.exp(-((p.y + .17) / .15) ** 2) * max(0., nz) ** 2 * (1. if p.x > 0. else (.5, 1.4)[shift])
                    k += .0060 * math.exp(-(p.x / .14) ** 2) * max(0., nz) ** 2 * t
                    # The seam at either shoulder pulls it in.
                    k += .0040 * math.exp(-((end - seam_at) / .0085) ** 2)
                at = p + n * (o - no * k)
                row.append((at, z - nz * k, no, nz, i))
            rows.append((p, n, t, row))
        count = len(rows[0][3])
        mark = lambda i, y: (.0018 if 5 < i < count - 4 and y < front + .22 and lv == 0 else REACH, 0. if i >= count - 2 else .0012 if i == count - 3 else REACH)
        sheet = [[(Vector((q.x, q.y, z)), mark(i, q.y)) for q, z, _, _, i in row] for _, _, _, row in rows]
        # Four more rows at either front end, where the cover rounds the frame's edge.
        def lead(row, n):
            out = []
            for inset, y in (((.0170, .0), (.0085, .0035), (.0028, .011)) if lv == 0 else ((.0150, .0),)):
                out.append([(Vector((q.x - n.x * no * inset, front - .0190 + y, z - nz * inset)), mark(i, q.y)) for q, z, no, nz, i in row])
            return out
        sheet = lead(rows[0][3], rows[0][1]) + sheet + lead(rows[-1][3], rows[-1][1])[::-1]
        outward(cover(kit, "roll", cloth, sheet, lods, own("roll", 0)), lambda p: Vector((0., 0., 1.)) if p.z > .55 else Vector((0., 0., 0.)))
        # Outside, down to the frame's lower edge.
        tall, sides = (7, 2)[lv], []
        dents = folds(97 + shift, 9, (.1, .12, run[-1] - .1, .46), (.16, .34), (.022, .040), (.0022, .0048), (70., 110.)) if lv == 0 else []
        def outer(p, n, tuck, length, k, back_in=0.):
            f = k / tall
            z = low + (tuck[1] + .0030 - low) * f
            o = tuck[0] + .0020 + .0040 * math.sin(math.pi * f) + .0045 * (1. - f) - back_in
            if lv == 0: o += (.0032 * rough(length, z, 5., 7. + shift) - crease(length, z, dents)) * math.sin(math.pi * min(1., f + .06))
            if k == tall: o = min(o, tuck[0] - .0060)
            return (Vector((p.x + n.x * o, p.y + n.y * o, z)), (REACH, .0004) if k == tall else None)
        for (p, n, tuck, t), length in zip(tucks, run): sides.append([outer(p, n, tuck, length, k) for k in range(tall + 1)])
        for side, where in ((0, 0), (-1, len(tucks) - 1)):
            p, n, tuck, t = tucks[where]
            more = [[outer(Vector((p.x, front - .0190 + y)), n, tuck, run[where], k, back_in) for k in range(tall + 1)] for y, back_in in (((.0005, .0180), (.0040, .0060), (.0120, .0020)) if lv == 0 else ((.0005, .0230),))]
            sides = more + sides if side == 0 else sides + more[::-1]
        outward(cover(kit, "outside", cloth, sides, lods, own("outside", 0)), lambda p: Vector((p.x, p.y - .05, 0.)))
        if lv == 0:
            line = [Vector((p.x + n.x * (tuck[0] + .0045), p.y + n.y * (tuck[0] + .0045), tuck[1] + .0015)) for p, n, tuck, t in tucks]
            seam(kit, "roll cord", cloth, line, .0042, 5, lods, own("roll", 0))
            for sign in (-1, 1):
                p, n, t, row = min(rows, key=lambda r: (r[0] - Vector((sign * .292, .262))).length_squared)
                seam(kit, "shoulder cord", cloth, [Vector((q.x + n.x * no * .0012, q.y + n.y * no * .0012, z + nz * .0012)) for q, z, no, nz, i in row[1:count - 2]], .0036, 5, lods, own("roll", 0))
            # Along the lower edge, round the corner in front and on below the arm's panel.
            o = tucks[0][2][0]
            round_ = [Vector((X + a, y, low + .0010)) for a, y in ((.2540 - X, front + .0020), (.2535 - X, front - .0060), (-wide(0.) + .0200, front - .0205), (o - .0135, front - .0205), (o + .0010, front - .0165))]
            foot_line = round_ + [Vector((p.x + n.x * (tuck[0] + .0060), p.y + n.y * (tuck[0] + .0060), low + .0010)) for p, n, tuck, t in tucks] + [Vector((-p.x, p.y, p.z)) for p in round_[::-1]]
            seam(kit, "lower cord", cloth, foot_line, .0040, 4, lods, own("outside", 0))
            for sign in (-1, 1):
                k = straight + 10 if sign > 0 else len(tucks) - 1 - straight - 10
                p, n, tuck, t = tucks[k]
                seam(kit, "corner cord", cloth, [outer(p, n, tuck, run[k], j)[0] + Vector((n.x, n.y, 0.)) * .0012 for j in range(tall + 1)], .0038, 5, lods, own("outside", 0))
        # The panel in front of either arm, sewn in with its cord.
        for sign, where in ((1, 0), (-1, -1)):
            face, tuck = section(rows[where][0], 0.)
            norms = []
            for i in range(len(face)):
                a, b = face[max(0, i - 1)], face[min(len(face) - 1, i + 1)]
                d = math.dist(a, b)
                norms.append(((a[1] - b[1]) / d, (b[0] - a[0]) / d))
            hw, cz = wide(0.), high(rows[where][0]) - .076
            rim = [(o - no * .0170, z - nz * .0170) for (o, z), (no, nz) in list(zip(face, norms))[2 if lv == 0 else 1:-2]]
            rim = [(-hw + .0200, low + .003)] + ([(-hw + .0195, .17), (-hw + .0190, .27)] if lv == 0 else []) + rim + [(tuck[0] - .0135, tuck[1] - .004)] + ([(tuck[0] - .0125, z) for z in (.40, .30, .19)] if lv == 0 else []) + [(tuck[0] - .0115, low + .003)]
            put = lambda o, y, z: Vector((sign * (X + o), y, z))
            skin, loops = Skin(), []
            spine = lambda z: (0. if z > cz else -.008 * min(1., (cz - z) / .07), min(z, cz + .02))
            for share, y in ((0., front - .0170), (.10, front - .0205), (.35, front - .0240), (.72, front - .0258)) if lv == 0 else ((0., front - .019), (.5, front - .024)):
                loops.append([skin.point(put(o + (spine(z)[0] - o) * share, y - (.0016 * rough(o, z, 14., 3. + sign) if share and lv == 0 else 0.), z + (max(low + .003, min(z, cz + .03)) - z) * share * .9), REACH, 0. if not share else REACH) for o, z in rim])
            for a, b in zip(loops, loops[1:]): skin.band(a, b)
            last, m = loops[-1], len(rim)
            for i in range(m // 2): skin.face(last[i], last[i + 1], last[m - 2 - i] if m - 2 - i > i + 1 else last[i + 1], last[m - 1 - i])
            outward(skin.made(kit, "arm panel", cloth, lods, number=own("arm panel", sign)), lambda p: Vector((0., -1., 0.)))
            seam(kit, "panel cord", cloth, [put(o, front - .0200, z) for o, z in rim], .0046, (6, 3)[lv], lods, own("roll", 0))
        # Between the arms: the deck and the border in front of it.
        deck_ = Skin()
        deck_.face(*[deck_.point((x, y, deck - .002)) for x, y in ((-.262, front + .003), (.262, front + .003), (.262, .285), (-.262, .285))])
        deck_.made(kit, "deck", cloth, lods)
        pulls = folds(95 + shift, 5, (-.22, .12, .22, .24), (.06, .14), (.014, .024), (.0018, .0038), (75., 105.)) if lv == 0 else []
        panel(kit, "front border", cloth, (-.2580, low), (.2580, .2420), lambda w: front + .004 - w, pulls, 5., lods, lv, ((18, 6), (4, 2))[lv], own("border", 0), .0060)
        panel(kit, "front lip", cloth, (-.2580, .2420), (.2580, deck - .002), lambda w: front + .004 - w, [], 7., lods, lv, ((14, 4), (4, 1))[lv], own("border", 1), .0070)
        if lv == 0:
            seam(kit, "border cord", cloth, [Vector((-.254 + .508 * k / 14., front + .0015, .2420 + .0020 * rough(k * .2, 0., 2.))) for k in range(15)], .0043, 5, lods, own("border", 0))
            seam(kit, "border cord", cloth, [Vector((-.254 + .508 * k / 6., front + .0020, low + .001)) for k in range(7)], .0040, 4, lods, own("border", 0))
        # The gauze reaches the frame's edge all round: in front to the arms' panels, behind along the bend.
        plan = sorted((p.y + n.y * (tuck[0] + .0020), p.x + n.x * (tuck[0] + .0020)) for p, n, tuck, _ in tucks if p.x > 0.)

        def reach(y):
            for (a, b), (c, d) in zip(plan, plan[1:]):
                if a <= y <= c: return b + (d - b) * (y - a) / max(c - a, 1e-6)
            return plan[0][1] if y < plan[0][0] else plan[-1][1]

        below(kit, -.400, .400, front + .0035, plan[-1][0] - .0002, low + .002, lv, lods, 4., reach)
        for sign in (-1, 1):
            patch = Skin()
            patch.face(*[patch.point((sign * x, y, low + .0020)) for x, y in ((.2520, front - .0200), (reach(front) - .0010, front - .0200), (reach(front) - .0010, front + .0040), (.2520, front + .0040))])
            outward(patch.made(kit, "gauze", worn("Prop_FabricChair"), lods), lambda p: Vector((0., 0., -1.)))
        # Square feet, tapered, with a nail under each.
        for k, (x, y) in enumerate(((-.355, -.335), (.355, -.335), (-.285, .292), (.285, .292))):
            rings = [[Vector((x + u, y + v, z)) for u, v in s.rounded(w, w, .004, (2, 1)[lv])] for z, w in ((.0015, .0300), (.0035, .0330), (.0860, .0480))]
            obj = solid(kit, "foot", wood, rings, lods, None, own("foot", k), lv == 0)
            obj["fr_grain"] = "z"
            if lv == 0: turned(kit, "foot nail", "Prop_Chrome", [(.0085, 0.), (.0095, .0010), (.0095, .0025)], 10, Matrix.Translation((x, y, 0.)), lods, wear=False, close=(True, False))
        # One cushion to sit on, one behind it.
        sat = (((-.070, -.05, .100, .160, .027), (.078, -.04, .100, .160, .025), (0., .01, .16, .16, .010)), ((-.050, -.06, .110, .165, .034), (.095, -.05, .095, .150, .020), (-.02, .02, .17, .16, .012)))[shift]
        m = Matrix.Translation(((0., -.008)[shift], -.1370, deck - .001)) @ Euler((0., math.radians((.3, -1.3)[shift]), math.radians((.4, -1.1)[shift]))).to_matrix().to_4x4()
        droop = lambda u, v, z: (u, v, z - (.018, .026)[shift] * (.35 + .65 * max(0., 1. - (u / .243) ** 2)) * max(0., min(1., z / .13)) * max(0., (-v - .12) / .17) ** 2)
        cushion(kit, "seat cushion", cloth, lambda u, v, z: m @ Vector((u, v, z)), (.4860, .5560, .1310), 22 + shift, lv, lods, own("seat cushion", 0), sat, .034, folds(160 + shift, 5, (-.12, -.16, .12, .12), (.12, .24), (.016, .025), (.0036, .0080), (60., 120.)) if lv == 0 else (), roll=droop)
        rake = (8.5, 10.0)[shift]
        m2 = Matrix.Translation(((0., .004)[shift], .2140, .3080)) @ Euler((math.radians(90. - rake), 0., 0.)).to_matrix().to_4x4() @ Matrix.Rotation(math.radians((.8, -2.4)[shift]), 4, "Z")
        def slump(u, v, z):
            f = (v + .220) / .440
            z = z * (1.10 - .22 * f) + .010 * math.sin(math.pi * min(1., f * 1.1))
            v -= (.020, .034)[shift] * max(0., f - .25) * (1. - (u / .24) ** 2) * (1.15 - .3 * z / .15)
            return u * (1.030 - .075 * f), v, z
        cushion(kit, "back cushion", cloth, lambda u, v, z: m2 @ Vector((u, v + .2260, z - .004)), (.4360, .4300, .1060), 32 + shift, lv, lods, own("back cushion", 0), ((.0, -.03, .15, .10, (.013, .018)[shift]), (.0, .10, .14, .07, .006)), .042,
                (folds(170 + shift, 3, (-.10, -.06, .10, .06), (.20, .32), (.018, .028), (.0060, .0110), (-14., 14.)) + folds(180 + shift, 3, (-.16, -.16, .16, -.08), (.08, .16), (.015, .022), (.003, .006), (55., 125.))) if lv == 0 else (), lumps=.0055, ear=.004, roll=slump, rear=True, corner=.046)
    for part in kit.parts:
        if "foot" in part.name: part["fr_stands"] = True
    s.fits(kit, data)


def build_ClubChair(kit): club(kit, "A")
def build_ClubChair__B(kit): club(kit, "B")
