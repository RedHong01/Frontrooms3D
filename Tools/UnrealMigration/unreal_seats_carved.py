"""The two carved armchairs of the hall for the Unreal build only: an open armchair in the manner of Louis XV (Unity's Kit_BergereChair, a scan)
and one in the manner of Queen Anne, the way American reproductions were made in the 1960s and 70s: walnut members with a bead along either edge,
legs that bend out and in again, a carved shell on the crest, the apron and the knees, velvet pulled over horsehair and held by brass nails.

Unity's sizes, collision, anchors, stands and heaps stay. What Unity shows as velvet on the scan's apron is wood again here.
Blender axes: a person sits facing -y, z up, the origin on the floor.
"""
import math

import bmesh
from mathutils import Matrix, Vector

import kitlib
import unreal_shapes as s
from unreal_seats_cloth import Skin, bowed, cord, crease, even, folds, inward, pad, quarters, rough, turned, use
from unreal_seats_sofa import below, cushion, outward
from unreal_shapes import tell
from unreal_wear import REACH, TOUCHED, own, worn

# The Bergere has no script of its own in Unity, so this module stands for one.
MODELS = {"unreal_seats_carved": ("Kit_BergereChair", "AB"), "queen_anne_armchair": ("Kit_QueenAnneArmchair", "A")}
NAME = "Kit_BergereChair"
SMOOTH_ANGLE, REFINE = 46., False


def smooth(points, steps):
    """A smooth line through points of any length (Catmull-Rom)."""
    if steps < 2: return [tuple(p) for p in points]
    p = [[2. * a - b for a, b in zip(points[0], points[1])]] + [list(q) for q in points] + [[2. * a - b for a, b in zip(points[-1], points[-2])]]
    out = []
    for a, b, c, d in zip(p, p[1:], p[2:], p[3:]):
        for k in range(steps):
            t = k / steps
            out.append(tuple(.5 * (2. * y + (z - x) * t + (2. * x - 5. * y + 4. * z - w) * t * t + (3. * y - x - 3. * z + w) * t ** 3) for x, y, z, w in zip(a, b, c, d)))
    return out + [tuple(points[-1])]


# Sections: across, towards the eye, metres to an edge that sticks out, metres to a fold.
MOULD = ((-.84, -1., .002, REACH), (.84, -1., .002, REACH), (1., -.74, .002, REACH), (1., .46, REACH, REACH), (.95, .84, .0006, REACH), (.76, 1., .0004, REACH), (.56, .88, .001, REACH), (.46, .58, REACH, .0003),
         (.20, .50, REACH, REACH), (-.20, .50, REACH, REACH), (-.46, .58, REACH, .0003), (-.56, .88, .001, REACH), (-.76, 1., .0004, REACH), (-.95, .84, .0006, REACH), (-1., .46, REACH, REACH), (-1., -.74, .002, REACH))
PLAIN_MOULD = ((-.9, -1., REACH, REACH), (.9, -1., REACH, REACH), (1., .6, REACH, REACH), (.7, 1., REACH, REACH), (-.7, 1., REACH, REACH), (-1., .6, REACH, REACH))


def soft(n, e=2.5, edge=REACH):
    out = []
    for k in range(n):
        a = 2. * math.pi * (k + .5) / n
        c, d = math.cos(a), math.sin(a)
        out.append((math.copysign(abs(c) ** (2. / e), c), math.copysign(abs(d) ** (2. / e), d), edge if abs(abs(c) - abs(d)) < .3 else REACH, REACH))
    return tuple(out)


def member(kit, name, slot, ctrl, shape, facing, lods, steps=4, kind=None, number=None, along=None, offset=(0., 0.), flat=False, before=None, after=None):
    """A carved member: a section swept along a smooth line. ctrl: (x, y, z, half across, half deep); facing: where the section's front looks;
    before, after: the next point of the member it meets at either end, so that both end in one plane."""
    line, skin, rows = smooth(ctrl, steps), Skin(), []
    ends = [before or line[0], *line, after or line[-1]]
    for i, p in enumerate(line):
        at, a, b = Vector(p[:3]), Vector(ends[i][:3]), Vector(ends[i + 2][:3])
        ahead = (b - a).normalized()
        f = Vector(facing(at) if callable(facing) else facing)
        f = (f - ahead * f.dot(ahead)).normalized()
        side = ahead.cross(f)
        row = [at + side * (u * p[3]) + f * (v * p[4]) for u, v, _, _ in shape]
        if flat:
            for q in row: q.z = max(0., q.z)
        rows.append([skin.point(q, o, k) for q, (_, _, o, k) in zip(row, shape)])
    for a, b in zip(rows, rows[1:]): skin.band(a, b)
    skin.face(*rows[0])
    skin.face(*rows[-1])
    obj = skin.made(kit, name, slot, lods, kind, number, solid=True)
    if along: obj["fr_grain"] = along
    obj["fr_uv_offset"] = offset
    return obj


# ---------------------------------------------------------------- carving
def on(origin, across, out, wrap=0., bend=0.):
    """A place on a surface: u across, v up, w out of it; wrap: how much the surface falls away to the sides, bend: upwards."""
    out = Vector(out).normalized()
    u_ = (Vector(across) - out * Vector(across).dot(out)).normalized()
    v_ = out.cross(u_)
    o = Vector(origin)
    return lambda u, v, w=0.: o + u_ * u + v_ * v + out * (w - wrap * u * u - bend * v * v)


def shell(kit, slot, put, wide, high, flutes, rise, lv, lods, spread=214., at=(0., 0.), number=None):
    """A carved shell: flutes that fan out from below, with a scalloped rim."""
    seg, rad = ((4, (.12, .30, .55, .80, .95, 1.)), (2, (.15, .6, 1.)))[lv]
    n, skin, rows = flutes * seg, Skin(), []
    for r in rad:
        row = []
        for c in range(n + 1):
            a = math.radians(90. - spread / 2. + spread * c / n)
            ridge = math.sin(math.pi * ((c % seg) / seg)) ** .75 if seg > 2 else float(c % 2)
            far = (.84 + .16 * ridge) * r
            lift = rise * math.sin(math.pi * min(1., .16 + .66 * r)) ** .8 * (.42 + .58 * ridge * min(1., r * 1.6)) if r < 1. else rise * .16
            row.append(skin.point(put(at[0] + wide * far * math.cos(a), at[1] + high * far * math.sin(a), lift), .0006 if ridge > .8 and r > .2 else REACH, .0002 if ridge < .1 else REACH))
        rows.append(row)
    rim = [skin.point(put(at[0] + wide * (.84 + .16 * (math.sin(math.pi * ((c % seg) / seg)) ** .75 if seg > 2 else float(c % 2))) * math.cos(math.radians(90. - spread / 2. + spread * c / n)),
                          at[1] + high * (.84 + .16 * (math.sin(math.pi * ((c % seg) / seg)) ** .75 if seg > 2 else float(c % 2))) * math.sin(math.radians(90. - spread / 2. + spread * c / n)), -.0030), REACH, .0002) for c in range(n + 1)]
    for inner, outer in zip(rows, rows[1:] + [rim]): skin.band(outer, inner, closed=False)
    obj = skin.made(kit, "carved shell", slot, lods, number=number)
    # The knot it grows from.
    if lv == 0: member(kit, "carved knot", slot, [(*put(at[0] - wide * .34, at[1] - high * .10, rise * .35), .0010, .0010), (*put(at[0] - wide * .16, at[1] - high * .02, rise * .55), rise * .42, rise * .42),
                                               (*put(at[0], at[1] - high * .04, rise * .75), rise * .58, rise * .58), (*put(at[0] + wide * .16, at[1] - high * .02, rise * .55), rise * .42, rise * .42), (*put(at[0] + wide * .34, at[1] - high * .10, rise * .35), .0010, .0010)], soft(6, 2.), lambda p: put(0., 0., 1.) - put(0., 0., 0.), lods, 2)
    return obj


def leaf(kit, slot, put, base, angle, length, wide, rise, lv, lods, curl=0., lobes=3, number=None):
    """A leaf with a rib, lobed edges and a tip that lies down."""
    n, skin, rows = (max(10, 4 * lobes), 3)[lv], Skin(), []
    u, v, a = base[0], base[1], math.radians(angle)
    for i in range(n + 1):
        t = i / n
        w = wide * math.sin(math.pi * (.10 + .88 * t)) ** .8 * (1. - (.26 * abs(math.sin(math.pi * lobes * t)) if lv == 0 else 0.))
        lift = rise * math.sin(math.pi * min(1., .22 + .78 * t)) ** .7
        row = []
        for q, h, o, k in ((-1., -.25, REACH, .0002), (-.55, 1., .0006, REACH), (0., .48, REACH, .0004), (.55, 1., .0006, REACH), (1., -.25, REACH, .0002)) if lv == 0 else ((-1., -.25, REACH, REACH), (0., .9, REACH, REACH), (1., -.25, REACH, REACH)):
            row.append(skin.point(put(u - math.sin(a) * w * q, v + math.cos(a) * w * q, lift * h if h > 0. else -.0015), o, k))
        rows.append(row)
        u, v, a = u + math.cos(a) * length / n, v + math.sin(a) * length / n, a + math.radians(curl) / n
    for p, q in zip(rows, rows[1:]): skin.band(q, p, closed=False)
    return skin.made(kit, "carved leaf", slot, lods, number=number)


def volute(kit, slot, put, centre, size, turns, first, thick, lods, sign=1., number=None, n=12):
    """A scroll that winds in on itself."""
    path = []
    for k in range(n + 1):
        t = k / n
        a, r = math.radians(first) + sign * 2. * math.pi * turns * t, size * (1. - .78 * t)
        path.append((*put(centre[0] + r * math.cos(a), centre[1] + r * math.sin(a), thick * (.30 + .9 * t)), thick * (1. - .35 * t), thick * (1. - .2 * t)))
    return member(kit, "carved scroll", slot, path, soft(6, 2.), lambda p: put(0., 0., 1.) - put(0., 0., 0.), lods, 1, number=number)


def nails(kit, points, size, lods):
    """Brass nails in a row: (place, the way each looks)."""
    mesh = bmesh.new()
    for at, out in points:
        out = Vector(out).normalized()
        a = out.orthogonal().normalized()
        b = out.cross(a)
        rings, top = [[mesh.verts.new(at + (a * math.cos(q) + b * math.sin(q)) * size * r + out * size * h) for q in (2. * math.pi * k / 7. for k in range(7))] for r, h in ((1., -.05), (.75, .30))], mesh.verts.new(at + out * size * .50)
        for i in range(7):
            mesh.faces.new((rings[0][i], rings[0][(i + 1) % 7], rings[1][(i + 1) % 7], rings[1][i]))
            mesh.faces.new((rings[1][i], rings[1][(i + 1) % 7], top))
    return tell(kit._new_object("nails", mesh, "Prop_Brass", "metres", "xz"), lods, wear=False)


def spaced(points, step):
    """Places at equal distances on a closed line of Vectors."""
    ends = points[1:] + points[:1]
    total = sum((b - a).length for a, b in zip(points, ends))
    count, out, k, gone = max(3, round(total / step)), [], 0, 0.
    for i in range(count):
        want = total * i / count
        while gone + (ends[k] - points[k]).length < want: gone, k = gone + (ends[k] - points[k]).length, k + 1
        out.append(points[k].lerp(ends[k], (want - gone) / max((ends[k] - points[k]).length, 1e-9)))
    return out


def sided(sides, cells):
    """An outline from its four sides (below, right, above, left, against the clock), each with the same number of points."""
    out = []
    for line in sides:
        line = [Vector(p) for p in line]
        lengths = [(b - a).length for a, b in zip(line, line[1:])]
        step, k, gone = sum(lengths) / cells, 0, 0.
        for i in range(cells):
            while k < len(lengths) - 1 and gone + lengths[k] < i * step - 1e-9: gone, k = gone + lengths[k], k + 1
            out.append(line[k].lerp(line[k + 1], min(1., (i * step - gone) / max(lengths[k], 1e-9))))
    return out


def quarters_in(sides, far):
    """The same four sides, moved into the outline by far metres, with their corners where the moved sides meet."""
    lines = [[Vector(p) for p in side] for side in sides]
    moved = []
    for line in lines:
        out = []
        for i, p in enumerate(line):
            ahead = (line[min(len(line) - 1, i + 1)] - line[max(0, i - 1)]).normalized()
            out.append(p + Vector((-ahead.y, ahead.x)) * far)
        moved.append(out)
    for k in range(4):
        a, b = moved[k - 1], moved[k]
        d, e, gap = (a[-1] - a[-2]).normalized(), (b[1] - b[0]).normalized(), b[0] - a[-1]
        cross = d.x * e.y - d.y * e.x
        corner = a[-1] + d * ((gap.x * e.y - gap.y * e.x) / cross) if abs(cross) > .2 else (a[-1] + b[0]) / 2.
        while len(a) > 2 and (a[-2] - a[0]).length > (corner - a[0]).length: a.pop()
        while len(b) > 2 and (b[1] - b[-1]).length > (corner - b[-1]).length: b.pop(0)
        a[-1] = b[0] = corner
    return moved


def apron(kit, slot, a, b, bow, high, drop, lv, lods, along, out, number, deep=.022):
    """A seat rail: a hollow face, a bead along a lower edge that swings. a, b: its ends in plan; drop(t): how far the edge hangs at t."""
    a, b, out = Vector(a), Vector(b), Vector((*out, 0.)).normalized()
    n, skin, rows = (22, 6)[lv], Skin(), []
    for i in range(n + 1):
        t = i / n
        p = a.lerp(b, t)
        at = Vector((p.x, p.y, 0.)) + out * bow * (1. - (2. * t - 1.) ** 2)
        low = high - drop(t)
        line = ((-deep, high, REACH, REACH), (0., high, .002, REACH), (.0008, high - .0035, REACH, REACH), (-.0030, high - (high - low) * .42, REACH, REACH), (-.0022, low + .0150, REACH, .0004), (.0024, low + .0125, .0010, REACH), (.0042, low + .0080, .0005, REACH),
                (.0026, low + .0025, .0008, REACH), (-.0030, low, .0015, REACH), (-deep + .003, low + .0020, REACH, REACH)) if lv == 0 else ((-deep, high, REACH, REACH), (0., high, REACH, REACH), (-.002, low + .016, REACH, REACH), (.0035, low + .008, REACH, REACH), (-.003, low, REACH, REACH), (-deep, low + .002, REACH, REACH))
        rows.append([skin.point(at + out * o + Vector((0., 0., z)), e, k) for o, z, e, k in line])
    for p, q in zip(rows, rows[1:]): skin.band(p, q)
    skin.face(*rows[0])
    skin.face(*rows[-1])
    obj = skin.made(kit, "apron", slot, lods, number=number, solid=True)
    obj["fr_grain"] = along
    return obj


def elbow(kit, cloth, path, wide, thick, lv, lods, number):
    """A small pad on an arm: path of (place, half width share), cloth drawn over and down."""
    n, skin, rows = (9, 4)[lv], Skin(), []
    line = [Vector(p) for p in path]
    m = len(line) - 1
    for i, p in enumerate(line):
        ahead = (line[min(m, i + 1)] - line[max(0, i - 1)]).normalized()
        side = ahead.cross(Vector((0., 0., 1.))).normalized()
        up = side.cross(ahead)
        e = (1. - abs(2. * i / m - 1.) ** 3.2) ** .5
        row = []
        for k in range(n + 1):
            a = math.pi * k / n
            c, d = math.cos(a), math.sin(a)
            row.append(skin.point(p + side * (math.copysign(abs(c) ** .8, c) * wide * (.35 + .65 * e)) + up * (thick * e * d ** .8 - .002 + (.0012 * rough(p.y, a, 20., 2.) * d * e if lv == 0 else 0.)), REACH if d < .8 else .0035, .0003 if k in (0, n) else REACH))
        rows.append(row)
    for a, b in zip(rows, rows[1:]): skin.band(a, b, closed=False)
    obj = skin.made(kit, "elbow pad", cloth, lods, number=number)
    return outward(obj, lambda p: Vector((0., 0., 1.)))


def arm_(kit, wood, arm, cut, shape, sign, lv, lods, number, offset):
    """An arm and, from its point cut on, the support below it: two pieces, each with its grain along itself."""
    steps = (2, 1)[lv]
    line, cut = smooth([(sign * x, y, z, a, b) for x, y, z, a, b in arm], steps), cut * steps
    member(kit, "arm", wood, line[:cut + 1], shape, (sign, 0., 0.), lods, 1, TOUCHED, number, "y", offset, after=line[cut + 1])
    member(kit, "arm support", wood, line[cut:], shape, (sign, 0., 0.), lods, 1, None, number, "z", (offset[0] + .37, offset[1] + .21), before=line[cut - 1])


# ---------------------------------------------------------------- Louis XV
TILT = math.radians(10.6)


def bergere(kit, form):
    use(kit)
    kitlib.register_slot("Prop_Brass", (.7, .52, .25), .3)
    data = s.dress(kit, "Kit_BergereChair")
    wood, cloth, shift = worn("Prop_WoodWalnut"), worn("Prop_VelvetPink"), "AB".index(form)
    st, ct = math.sin(TILT), math.cos(TILT)
    flat = lambda u, v, w=0.: Vector((u, .2170 + v * st - w * ct, .5040 + v * ct + w * st))
    behind = lambda u, v, w=0.: flat(-u, v, -w)
    N = flat(0., 0., 1.) - flat(0., 0., 0.)
    stile = [(.2030, -.004), (.2085, .060), (.2175, .150), (.2255, .250), (.2300, .340), (.2305, .395), (.2262, .432)]
    crest = [(.2262, .432), (.2120, .4600), (.1870, .4690), (.1580, .4690), (.1280, .4760), (.0980, .4940), (.0660, .5150), (.0340, .5285), (0., .5325)]
    crest += [(-u, v) for u, v in crest[-2::-1]]
    sill = [(-.2030, -.004), (-.1300, -.0045), (-.0600, -.0120), (0., -.0150), (.0600, -.0120), (.1300, -.0045), (.2030, -.004)]
    for lv in (0, 1):
        lods, fine = str(lv), lv == 0
        mould = (MOULD, PLAIN_MOULD)[lv]
        # The frame of the back: two stiles, the crest and the sill, each from its own board.
        per = 3 if fine else 1
        whole = smooth(stile + crest[1:] + [(-u, v) for u, v in stile[-2::-1]], per)
        first, last = (len(stile) - 1) * per, (len(stile) + len(crest) - 2) * per
        post_, rim_ = whole[:first + 1:1 if fine else 2], [p for k, p in enumerate(whole[first:last + 1]) if fine or k % 2 == 0 or k in (1, last - first - 1)]
        for sign in (-1, 1):
            # Its lower end goes into the leg.
            root = [(*flat(sign * .2110, -.0360), .0125, .0115), (*flat(sign * .2065, -.0190), .0165, .0150)]
            member(kit, "stile", wood, root + [(*flat(sign * u, v), .0185, .0165) for u, v in post_], mould, N, lods, 1, number=own("stile", sign + 3 * shift), along="z", offset=(.3 * sign + .1 * shift, .2), after=flat(sign * rim_[1][0], rim_[1][1]))
        member(kit, "crest", wood, [(*flat(u, v), .0185 + .0030 * math.exp(-(u / .07) ** 2), .0165) for u, v in rim_], mould, N, lods, 1, number=own("crest", shift), along="x", offset=(.1, .7), before=flat(*post_[-2]), after=flat(-post_[-2][0], post_[-2][1]))
        member(kit, "sill", wood, [(*flat(u, v), .0165, .0160) for u, v in ([(-.1900, -.0041)] + sill[1:-1] + [(.1900, -.0041)])[::1 if fine else 3]], mould, N, lods, (2, 1)[lv], number=own("sill", shift), along="x", offset=(.5, .1))
        # Velvet inside the frame, in front over hair and behind over board, each with its row of nails.
        whole = smooth(stile + crest[1:] + [(-u, v) for u, v in stile[-2::-1]], 6)
        first, last = (len(stile) - 1) * 6, (len(stile) + len(crest) - 2) * 6
        sides = (smooth(sill, 4), whole[:first + 1], whole[first:last + 1], whole[last:])
        mirrored = ([(-u, v) for u, v in sides[0][::-1]], [(-u, v) for u, v in sides[3][::-1]], [(-u, v) for u, v in sides[2][::-1]], [(-u, v) for u, v in sides[1][::-1]])
        lines = folds(200 + shift, 7, (-.14, .05, .14, .38), (.10, .22), (.014, .024), (.0018, .0040), (-25., 205.)) if fine else []
        leant = ((.018, .012), (-.030, .018))[shift]

        def front_(u, v, d):
            w = .0135 + .0290 * (1. - (1. - min(d / .11, 1.)) ** 2.3)
            w -= leant[1] * math.exp(-((u - leant[0]) / .11) ** 2 - ((v - .26) / .12) ** 2)
            return w + (.0022 * rough(u, v, 9., 3. + shift) * min(1., d / .05) - crease(u, v, lines) * min(1., d / .03) if fine else 0.)

        side = [(.0000, .0020, (REACH, 0.)), (-.0012, .0075, (REACH, .002)), (.0010, .0125, None)] if fine else [(0., .004, (REACH, 0.)), (.0010, .0125, None)]
        # From afar its few points cut the corners, so it goes further in under the wood.
        inner = quarters_in(sides, (.0100, .0040)[lv])
        pad(kit, "back velvet", cloth, flat, None, side, ((.007, .018, .036), (.014,))[lv], front_, (13, 6)[lv], lods, number=own("velvet", 1 + 4 * shift), pucker=(.0022, 0.)[lv], seed=4. + shift, four=inner)
        few = (9, 4)[lv]
        pad(kit, "outside back", cloth, behind, None, [(0., .0080, (REACH, 0.)), (.0005, .0120, None)], ((.012,), ())[lv], lambda u, v, d: .0122 + .0075 * (1. - (1. - min(d / .09, 1.)) ** 2) + (.0020 * rough(u, v, 7., 8. + shift) * min(1., d / .04) if fine else 0.), few, lods, number=own("velvet", 2 + 4 * shift), pucker=(.0012, 0.)[lv], seed=6., four=quarters_in(mirrored, (.0100, .0040)[lv]))
        if fine:
            rim = inward(sided(sides, 40), .0155)
            nails(kit, [(flat(p.x, p.y, .0178), N) for p in spaced(rim, .0165)], .0050, lods)
            nails(kit, [(behind(p.x, p.y, .0138), -N) for p in spaced([Vector((-q.x, q.y)) for q in rim], .0165)], .0050, lods)
        else:
            cord(kit, "nails", "Prop_Brass", [flat(p.x, p.y, .0145) for p in inward(sided(sides, 12), .0165)], .0032, 3, N, lods)
        # Legs: out at the knee, in at the ankle, out again at the toe.
        knee = soft((12, 8)[lv], (2.6, 2.1)[lv], .0016)
        for sign in (-1, 1):
            for end, path in (("front", ((.2900, -.2850, .3690, .0170), (.2920, -.2870, .3640, .0222), (.2985, -.2940, .3400, .0250), (.3060, -.3020, .3040, .0270), (.3025, -.2990, .2520, .0228), (.2935, -.2900, .1900, .0174), (.2862, -.2822, .1280, .0140), (.2848, -.2806, .0880, .0130), (.2890, -.2850, .0560, .0140), (.2975, -.2940, .0330, .0172), (.3045, -.3010, .0160, .0188), (.3060, -.3025, .0030, .0165))),
                              ("rear", ((.2045, .2240, .5200, .0110), (.2110, .2080, .4700, .0170), (.2240, .2040, .4200, .0190), (.2330, .2040, .3660, .0210), (.2370, .2070, .3100, .0222), (.2335, .2035, .2520, .0196), (.2270, .1970, .1900, .0162), (.2205, .1910, .1280, .0136), (.2195, .1900, .0880, .0128), (.2235, .1940, .0560, .0138), (.2310, .2010, .0330, .0164), (.2365, .2065, .0160, .0178), (.2375, .2075, .0030, .0160)))):
                way = Vector((sign, -1. if end == "front" else 1., 0.))
                member(kit, "leg", wood, [(sign * x, y, z, r, r) for x, y, z, r in (path if fine else path[1::2] if end == "front" else path[::2])], knee, way, lods, (2, 2)[lv], number=own("leg " + end, sign + 3 * shift), along="z", offset=(.27 * sign + (.4 if end == "front" else .1), .13 + .2 * shift), flat=True)
                if end == "front":
                    # A shell on the knee, a leaf down the shin, a curl on the toe.
                    o = way.normalized()
                    top = Vector((sign * .3070, -.3030, .3100)) + o * .0262
                    put = on(top, (-o.y * 1., o.x * 1., 0.), (o.x, o.y, .10), 16., 4.)
                    shell(kit, wood, put, .0190, .0270, 5, .0052, lv, lods, number=own("knee", sign))
                    if fine:
                        leaf(kit, wood, on(top - Vector((0., 0., .006)) - o * .0012, (-o.y, o.x, 0.), (o.x, o.y, -.16), 18., 1.6), (0., -.002), -90., .066, .0118, .0046, lv, lods, 0., 4, own("shin", sign))
                        toe = Vector((sign * .3045, -.3010, .0180)) + o * .0176
                        for turn_ in (-1., 1.): volute(kit, wood, on(toe, (-o.y, o.x, 0.), (o.x, o.y, .35), 20.), (.0072 * turn_, .004), .0080, .9, -90., .0030, lods, turn_, own("toe", sign))
                    for turn_ in (-1, 1):
                        q = math.radians(54. * turn_)
                        aside = Vector((o.x * math.cos(q) - o.y * math.sin(q), o.x * math.sin(q) + o.y * math.cos(q), 0.))
                        if fine: leaf(kit, wood, on(Vector((sign * .3050, -.3010, .3180)) + aside * .0262, (-aside.y, aside.x, 0.), aside, 12., 0.), (-.004 * turn_, .010), 90. - 145. * turn_, .050, .0100, .0042, lv, lods, 40. * turn_, 3, own("knee leaf", turn_ + 3 * sign))
        # Rails, with carving in the middle of three of them.
        swing = lambda t: .0480 + .0150 * math.exp(-((t - .5) / .115) ** 2) + .0100 * math.exp(-((t - .5) / .46) ** 8) * -1. + .0135 * (abs(2. * t - 1.) ** 5)
        apron(kit, wood, (-.2960, -.3020), (.2960, -.3020), .0170, .3660, swing, lv, lods, "x", (0., -1.), own("apron", 0))
        for sign in (-1, 1): apron(kit, wood, (sign * .3080, -.2900), (sign * .2420, .2040), .0110, .3660, lambda t: .0440 + .0110 * math.exp(-((t - .48) / .13) ** 2) + .0100 * abs(2. * t - 1.) ** 5, lv, lods, "y", (sign * .99, .13), own("apron", sign))
        apron(kit, wood, (.2260, .2050), (-.2260, .2050), .0060, .3660, lambda t: .0440 + .0080 * abs(2. * t - 1.) ** 5, lv, lods, "x", (0., 1.), own("apron", 2))
        put = on((0., -.3185, .3260), (1., 0., 0.), (0., -1., 0.), 0., 0.)
        shell(kit, wood, put, .0300, .0240, 7, .0062, lv, lods, at=(0., -.0060), number=own("apron shell", 0))
        for sign in (-1, 1):
            for base, angle, length, wide, curl in (((.022, -.004), 8., .058, .0100, 22.), ((.030, .004), 34., .034, .0075, -46.), ((.072, .000), -6., .046, .0080, 34.))[:3 if fine else 1]:
                leaf(kit, wood, on((0., -.3170, .3260), (1., 0., 0.), (0., -1., 0.), .18), (sign * base[0], base[1]), angle if sign > 0 else 180. - angle, length, wide, .0046, lv, lods, curl * sign, 3, own("apron leaf", sign))
            if fine:
                mid = Vector((sign * (.2750 + .0110 + .0015), -.0530, .3270))
                face = on(mid, (0., sign, 0.), (sign * .99, .13, 0.), .25)
                shell(kit, wood, face, .0190, .0150, 5, .0045, lv, lods, at=(0., -.004), number=own("side shell", sign))
                for turn_ in (-1, 1): leaf(kit, wood, face, (.013 * turn_, -.003), 90. - 82. * turn_, .046, .0085, .0040, lv, lods, 24. * turn_, 3, own("side leaf", turn_ + 3 * sign))
        # Carving on the crest and the sill.
        top = flat(0., .5325, .0120)
        put = on(top, (1., 0., 0.), N, .6)
        shell(kit, wood, put, .0340, .0280, 7, .0085, lv, lods, at=(0., -.0030), number=own("crest shell", 0))
        for sign in (-1, 1):
            for (u, v), angle, length, wide, curl in (((.0240, .5275), -14., .060, .0110, -16.), ((.0300, .5370), 12., .040, .0080, -58.), ((.0780, .5100), -32., .054, .0095, 26.), ((.1560, .4700), 12., .050, .0092, -34.), ((.2230, .4450), 128., .044, .0095, 40.), ((.2290, .4260), -96., .056, .0088, 6.))[:6 if fine else 1]:
                leaf(kit, wood, on(flat(sign * u, v, .0105), (1., 0., 0.), N), (0., 0.), angle if sign > 0 else 180. - angle, length, wide, .0052, lv, lods, curl * sign, 3, own("crest leaf", sign))
            if fine:
                volute(kit, wood, on(flat(sign * .1120, .4880, .0110), (1., 0., 0.), N), (0., 0.), .0080, 1.2, 90. - 60. * sign, .0030, lods, sign, own("crest scroll", sign))
                volute(kit, wood, on(flat(sign * .2130, .4625, .0110), (1., 0., 0.), N), (0., 0.), .0105, 1.2, 90. + 70. * sign, .0032, lods, -sign, own("crest scroll", sign))
        if fine:
            put = on(flat(0., -.0150, .0110), (1., 0., 0.), N)
            shell(kit, wood, put, .0230, .0160, 5, .0052, lv, lods, at=(0., -.005), number=own("sill shell", 0))
            for sign in (-1, 1): leaf(kit, wood, put, (.016 * sign, -.002), 90. - 84. * sign, .046, .0080, .0042, lv, lods, 18. * sign, 3, own("sill leaf", sign))
        # Arms: back from a scroll over the supports, which stand back on the rails.
        for sign in (-1, 1):
            arm = ((.2340, .2480, .6930, .0165, .0150), (.2520, .2180, .6870, .0165, .0152), (.2805, .1500, .6755, .0158, .0172), (.3020, .0600, .6680, .0152, .0198), (.3088, -.0300, .6655, .0152, .0212), (.3098, -.1000, .6640, .0158, .0222), (.3090, -.1420, .6565, .0165, .0225), (.3085, -.1575, .6390, .0165, .0218),
                   (.3075, -.1530, .6120, .0155, .0192), (.3060, -.1500, .5700, .0152, .0178), (.3055, -.1610, .5200, .0160, .0172), (.3065, -.1880, .4700, .0178, .0175), (.3025, -.2160, .4200, .0200, .0172), (.2920, -.2320, .3700, .0225, .0160), (.2895, -.2335, .3460, .0230, .0150))
            arm_(kit, wood, arm, 7, soft((12, 8)[lv], (2.7, 2.1)[lv], .0012), sign, lv, lods, own("arm", sign + 3 * shift), (.21 * sign, .4 + .3 * shift))
            if fine:
                hub = on((sign * .3299, -.1480, .6475), (0., sign, 0.), (sign, 0., 0.), 9., 9.)
                volute(kit, wood, hub, (0., 0.), .0120, 1.7, 90., .0020, lods, -1., own("arm scroll", sign), 18)
                leaf(kit, wood, on((sign * .3095, -.1608, .6618), (1., 0., 0.), (0., -.72, .70), 18., 10.), (0., -.004), 90., .060, .0085, .0026, lv, lods, 0., 2, own("arm leaf", sign))
            centre = [(sign * x, y, z) for x, y, z, _, _ in smooth(arm[2:6], (4, 2)[lv])]
            over = [(x, y, z + .0065) for x, y, z in centre[1:-2 if fine else None]]
            elbow(kit, cloth, over, .0221, .0260, lv, lods, own("elbow", sign))
            if fine:
                down, m = [], len(over) - 1
                for side_ in (-1, 1):
                    for k in range(m):
                        p, q = Vector(over[k]), Vector(over[k + 1])
                        out = (q - p).cross(Vector((0., 0., 1.))).normalized() * side_
                        for t in (0., .5):
                            # They keep to the pad's edge, which draws in at both ends.
                            e = (1. - abs(2. * (k + t) / m - 1.) ** 3.2) ** .5
                            if e > .75: down.append((p.lerp(q, t) + out * (.0221 * (.35 + .65 * e) + .0004) + Vector((0., 0., .0005)), out + Vector((0., 0., .25))))
                nails(kit, down, .0042, lods)
        # The seat: tight velvet over springs, sat down in the middle, nailed along the rails.
        cells = (17, 8)[lv]
        ground = even(bowed(.5880, .4660, .4900, (.032, .030, .030, .032), (.0160, .0090, .0040)), 4 * cells)
        put = lambda u, v, w: Vector((u, v - .0530, w))
        lines = folds(210 + shift, 6, (-.16, -.12, .16, .14), (.12, .26), (.016, .026), (.0028, .0058), (50., 130.)) + folds(220 + shift, 6, (-.24, -.20, .24, .16), (.07, .13), (.014, .020), (.0020, .0044)) if fine else []
        where = ((0., .02, .020), (.030, .00, .027))[shift]

        def seat_(u, v, d):
            w = .4030 + .0560 * (1. - (1. - min(d / .17, 1.)) ** 2.1)
            w -= where[2] * math.exp(-((u - where[0]) / .15) ** 2 - ((v - where[1]) / .13) ** 2)
            return w + (.0032 * rough(u, v, 7., 9. + shift) * min(1., d / .05) - crease(u, v, lines) * min(1., d / .03) if fine else 0.)

        side = [(.0030, .3640, (REACH, 0.)), (.0000, .3700, (REACH, .0020)), (-.0060, .3800, None), (-.0070, .3920, None), (-.0020, .4010, None)] if fine else [(.0020, .3660, (REACH, 0.)), (-.0060, .3860, None), (-.0020, .4010, None)]
        pad(kit, "seat velvet", cloth, put, None, side, ((.010, .024, .046), (.020,))[lv], seat_, (14, 6)[lv], lods, four=quarters(bowed(.5880, .4660, .4900, (.032, .030, .030, .032), (.0160, .0090, .0040))), number=own("velvet", 4 * shift), sides=(lambda t, p: .0016 * rough(p.x, p.y, 16., 2.)) if fine else None, pucker=(.0026, 0.)[lv], seed=2. + shift)
        if fine:
            edge = [Vector((p.x, p.y)) for p in even(bowed(.5880, .4660, .4900, (.032, .030, .030, .032), (.0160, .0090, .0040)), 200)]
            mid = Vector((0., 0.))
            row = []
            for p in spaced(edge, .0165):
                out = Vector((p.x / .30 if abs(p.x) > .22 else 0., p.y / .25 if abs(p.y) > .21 else 0.)).normalized()
                row.append((put(p.x, p.y, .3705) + Vector((out.x, out.y, 0.)) * .0012, (out.x, out.y, .12)))
            nails(kit, row, .0050, lods)
        else: cord(kit, "nails", "Prop_Brass", [put(p.x, p.y, .3705) for p in ground], .0036, 3, Vector((0., 0., 1.)), lods)
        below(kit, -.300, .300, -.300, .195, .3400, lv, lods, 4., lambda y: .292 - .066 * (y + .300) / .495)
    for part in kit.parts:
        if "velvet" not in part.name and "nails" not in part.name: part["fr_stands"] = True
    s.fits(kit, data)


# ---------------------------------------------------------------- Queen Anne
BEADED = ((-.85, -1., .002, REACH), (.85, -1., .002, REACH), (1., -.62, .002, REACH), (1., .30, REACH, REACH), (.82, .82, REACH, REACH), (.40, 1., .0016, REACH), (-.14, .90, REACH, REACH), (-.42, .60, REACH, .0003), (-.60, .58, REACH, .0003),
          (-.70, .80, .0005, REACH), (-.86, .78, .0005, REACH), (-1., .44, REACH, REACH), (-1., -.62, .002, REACH))


def queen(kit):
    use(kit)
    kitlib.register_slot("Prop_Brass", (.7, .52, .25), .3)
    data = s.dress(kit, "Kit_QueenAnneArmchair")
    wood, cloth = worn("Prop_WoodWalnut"), worn("Prop_VelvetPink")
    st, ct = math.sin(math.radians(12.)), math.cos(math.radians(12.))
    flat = lambda u, v, w=0.: Vector((u, .2920 + v * st - w * ct, .7140 + v * ct + w * st))
    behind = lambda u, v, w=0.: flat(-u, v, -w)
    N = flat(0., 0., 1.) - flat(0., 0., 0.)
    stile = [(.2380, -.284), (.2540, -.246), (.2630, -.190), (.2670, -.100), (.2620, .000), (.2530, .080), (.2400, .144), (.2210, .196)]
    crest = [(.2210, .196), (.1980, .2345), (.1660, .2660), (.1280, .2890), (.0860, .3040), (.0430, .3120), (0., .3145)]
    crest += [(-u, v) for u, v in crest[-2::-1]]
    sill = [(-.2380, -.284), (-.1200, -.2980), (0., -.3010), (.1200, -.2980), (.2380, -.284)]
    whole = smooth(stile + crest[1:] + [(-u, v) for u, v in stile[-2::-1]], 6)
    first, last = (len(stile) - 1) * 6, (len(stile) + len(crest) - 2) * 6
    sides = (smooth(sill, 6), whole[:first + 1], whole[first:last + 1], whole[last:])
    mirrored = ([(-u, v) for u, v in sides[0][::-1]], [(-u, v) for u, v in sides[3][::-1]], [(-u, v) for u, v in sides[2][::-1]], [(-u, v) for u, v in sides[1][::-1]])
    for lv in (0, 1):
        lods, fine = str(lv), lv == 0
        shape, skip = (BEADED, PLAIN_MOULD)[lv], (2, 6)[lv]
        W = .0300
        for sign in (-1, 1):
            # All four go round against the clock, so that the section's bead lies inside.
            line = [(*flat(sign * u, v, W), .0165, .0200) for u, v in whole[:first + 1:skip]][::sign]
            member(kit, "stile", wood, line, shape, N, lods, 1, number=own("stile", sign), along="z", offset=(.3 * sign, .2), **{"after" if sign > 0 else "before": flat(sign * whole[first + skip][0], whole[first + skip][1], W)})
        member(kit, "crest", wood, [(*flat(u, v, W), .0168 + .0040 * math.exp(-(u / .08) ** 2), .0202) for u, v in whole[first:last + 1:skip]], shape, N, lods, 1, number=own("crest", 0), along="x", offset=(.1, .7), before=flat(*whole[first - skip], W), after=flat(*whole[last + skip], W))
        member(kit, "sill", wood, [(*flat(u, v, W), .0165, .0190) for u, v in smooth(sill, (4, 1)[lv])], shape, N, lods, 1, number=own("sill", 0), along="x", offset=(.5, .1))
        # Velvet in front over hair, behind over webbing, each with a cord along the wood.
        lines = folds(240, 8, (-.16, -.20, .16, .16), (.12, .26), (.016, .026), (.0024, .0052), (-25., 205.)) if fine else []

        def front_(u, v, d):
            w = .0460 + .0330 * (1. - (1. - min(d / .13, 1.)) ** 2.2) + .0070 * math.exp(-((v + .13) / .10) ** 2) * min(1., d / .06)
            w -= .0140 * math.exp(-((u + .01) / .13) ** 2 - ((v - .04) / .14) ** 2)
            return w + (.0026 * rough(u, v, 8., 13.) * min(1., d / .05) - crease(u, v, lines) * min(1., d / .03) if fine else 0.)

        edge = [(.0000, .0300, (REACH, 0.)), (-.0010, .0400, (REACH, .002)), (.0010, .0455, None)] if fine else [(0., .034, (REACH, 0.)), (.0010, .0455, None)]
        pad(kit, "back velvet", cloth, flat, None, edge, ((.007, .018, .038), (.014,))[lv], front_, (13, 6)[lv], lods, four=quarters_in(sides, (.0100, .0040)[lv]), number=own("velvet", 1), pucker=(.0026, 0.)[lv], seed=14.)
        few = (10, 4)[lv]
        pad(kit, "outside back", cloth, behind, None, [(0., -.0160, (REACH, 0.)), (.0005, -.0120, None)], ((.012,), ())[lv], lambda u, v, d: -.0116 + .0090 * (1. - (1. - min(d / .09, 1.)) ** 2) + (.0024 * rough(u, v, 7., 18.) * min(1., d / .04) if fine else 0.), few, lods, number=own("velvet", 2), pucker=(.0014, 0.)[lv], seed=6., four=quarters_in(mirrored, (.0100, .0040)[lv]))
        if fine:
            for z, place, out, ring in ((.0470, flat, N, sides), (-.0105, behind, -N, mirrored)):
                cord(kit, "gimp", cloth, [place(p.x, p.y, z) for p in inward(sided(ring, 24), .0120)], .0036, 4, out, lods, own("gimp", 0))
        # Front legs: a knee, a thin ankle, a round pad for a foot. Rear legs: square, leaning back.
        for sign in (-1, 1):
            o = Vector((sign, -1., 0.)).normalized()
            path = ((-.002, .4000, .0190), (.000, .3930, .0240), (.008, .3520, .0262), (.027, .3040, .0272), (.017, .2520, .0222), (.002, .1920, .0168), (-.010, .1250, .0132), (-.014, .0680, .0116), (-.008, .0400, .0122), (.003, .0240, .0140), (.009, .0160, .0150))
            member(kit, "leg", wood, [(sign * .285 + o.x * d, -.255 + o.y * d, z, a, a) for d, z, a in (path if fine else path[1::2])], soft((12, 8)[lv], (2.5, 2.1)[lv], .0016), o, lods, 2, number=own("leg", sign), along="z", offset=(.27 * sign, .13))
            turned(kit, "pad foot", wood, [(.0200, 0.), (.0285, .0008), (.0316, .0042), (.0320, .0075), (.0296, .0128), (.0230, .0180), (.0165, .0216), (.0130, .0250)] if fine else [(.0285, 0.), (.0320, .0070), (.0160, .0220)], (22, 9)[lv], Matrix.Translation((sign * .285 + o.x * .012, -.255 + o.y * .012, 0.)), lods, number=own("leg", sign), wear=False)
            post = ((.2640, .2260, .5300, .0160, .0150), (.2625, .2250, .4700, .0180, .0165), (.2615, .2390, .4050, .0190, .0185), (.2620, .2620, .3350, .0190, .0190), (.2660, .2980, .2100, .0172, .0178), (.2700, .3290, .0900, .0152, .0160), (.2720, .3480, .0030, .0140, .0150))
            member(kit, "rear leg", wood, [(sign * x, y, z, a, b) for x, y, z, a, b in post], soft((12, 8)[lv], (4.2, 2.1)[lv], .0012), (1., 0., 0.), lods, (2, 1)[lv], number=own("rear leg", sign), along="z", offset=(.33 * sign, .5), flat=True)
            top = Vector((sign * .285, -.255, .3120)) + o * .0500
            shell(kit, wood, on(top, (-o.y, o.x, 0.), (o.x, o.y, .16), 15., 4.), .0200, .0300, 7, .0056, lv, lods, number=own("knee", sign))
            if fine:
                leaf(kit, wood, on(top - Vector((0., 0., .006)) - o * .0020, (-o.y, o.x, 0.), (o.x, o.y, -.24), 18., 1.6), (0., -.002), -90., .070, .0125, .0048, lv, lods, 0., 4, own("shin", sign))
                for turn_ in (-1, 1):
                    q = math.radians(56. * turn_)
                    aside = Vector((o.x * math.cos(q) - o.y * math.sin(q), o.x * math.sin(q) + o.y * math.cos(q), 0.))
                    volute(kit, wood, on(Vector((sign * .285, -.255, .3260)) + o * .010 + aside * .0262, (-aside.y, aside.x, 0.), aside), (.004 * -turn_, .000), .0135, 1.3, 90. + 80. * turn_, .0036, lods, -turn_, own("knee scroll", turn_ + 3 * sign))
        swing = lambda t: .0500 + .0190 * math.exp(-((t - .5) / .13) ** 2) + .0120 * abs(2. * t - 1.) ** 5
        apron(kit, wood, (-.2850, -.2720), (.2850, -.2720), .0500, .3950, swing, lv, lods, "x", (0., -1.), own("apron", 0), .026)
        for sign in (-1, 1): apron(kit, wood, (sign * .2990, -.2450), (sign * .2760, .2560), .0050, .3950, lambda t: .0520 + .0060 * abs(2. * t - 1.) ** 5, lv, lods, "y", (sign, .05), own("apron", sign), .026)
        apron(kit, wood, (.2550, .2740), (-.2550, .2740), .0020, .3950, lambda t: .0500, lv, lods, "x", (0., 1.), own("apron", 2), .026)
        put = on((0., -.3212, .3480), (1., 0., 0.), (0., -1., 0.), .5)
        shell(kit, wood, put, .0310, .0250, 7, .0066, lv, lods, at=(0., -.0100), number=own("apron shell", 0))
        for sign in (-1, 1):
            for base, angle, length, wide, curl in (((.023, -.010), 6., .066, .0105, 24.), ((.030, .000), 32., .036, .0080, -44.))[:2 if fine else 1]:
                leaf(kit, wood, put, (sign * base[0], base[1]), angle if sign > 0 else 180. - angle, length, wide, .0050, lv, lods, curl * sign, 3, own("apron leaf", sign))
        # The crest: a shell between leaves that lie along the rail.
        put = on(flat(0., .3145, W + .0150), (1., 0., 0.), N, .6)
        shell(kit, wood, put, .0340, .0275, 9, .0090, lv, lods, at=(0., -.0030), number=own("crest shell", 0))
        for sign in (-1, 1):
            for (u, v), angle, length, wide, curl in (((.0250, .3095), -8., .074, .0125, 2.), ((.0300, .3175), 10., .044, .0085, -54.), ((.0880, .3030), -20., .060, .0100, 6.))[:3 if fine else 1]:
                leaf(kit, wood, on(flat(sign * u, v, W + .0140), (1., 0., 0.), N), (0., 0.), angle if sign > 0 else 180. - angle, length, wide, .0058, lv, lods, curl * sign, 3, own("crest leaf", sign))
            if fine: volute(kit, wood, on(flat(sign * .1560, .2720, W + .0150), (1., 0., 0.), N), (0., 0.), .0110, 1.3, 90. - 60. * sign, .0034, lods, sign, own("crest scroll", sign))
        # Arms with a shepherd's crook: they run out over the support and roll down in front.
        for sign in (-1, 1):
            arm = ((.2620, .2560, .6960, .0175, .0170), (.2700, .2260, .6920, .0170, .0180), (.2980, .1800, .6835, .0158, .0198), (.3155, .1000, .6710, .0148, .0215), (.3210, .0000, .6625, .0148, .0222), (.3195, -.1100, .6585, .0152, .0222), (.3115, -.2000, .6580, .0175, .0215), (.3075, -.2345, .6475, .0205, .0200), (.3060, -.2530, .6200, .0200, .0185),
                   (.3040, -.2590, .5700, .0190, .0158), (.3010, -.2560, .5050, .0188, .0148), (.2950, -.2490, .4300, .0205, .0150), (.2900, -.2430, .3750, .0215, .0152))
            arm_(kit, wood, arm, 8, soft((12, 8)[lv], (2.5, 2.1)[lv], .0012), sign, lv, lods, own("arm", sign), (.21 * sign, .4))
            if fine:
                hub = on((sign * .3262, -.2350, .6440), (0., sign, 0.), (sign, 0., 0.), 9., 9.)
                volute(kit, wood, hub, (0., 0.), .0145, 1.9, 90., .0021, lods, -1., own("arm scroll", sign), 20)
            over = [(sign * x, y, z + .0065) for x, y, z, _, _ in smooth(arm[2:6], (4, 2)[lv])][1:-2 if fine else None]
            elbow(kit, cloth, over, .0230, .0305, lv, lods, own("elbow", sign))
        # A sprung deck, sewn to the rails with a cord, and the loose cushion that lies on it.
        cells = (15, 7)[lv]
        plan = bowed(.5780, .5140, .5240, (.030, .034, .034, .030), (.0480, .0060, .0040))
        ground = even(plan, 4 * cells)
        put = lambda u, v, w: Vector((u, v - .0040, w))
        pulls = folds(250, 7, (-.24, -.20, .24, .20), (.08, .18), (.014, .022), (.0020, .0040)) if fine else []
        side = [(.0020, .3900, (REACH, 0.)), (-.0030, .3975, None), (-.0060, .4100, None), (-.0040, .4220, None), (.0030, .4290, None)] if fine else [(.0020, .3920, (REACH, 0.)), (-.0050, .4120, None), (.0030, .4290, None)]
        pad(kit, "deck velvet", cloth, put, None, side, ((.014, .040), (.030,))[lv], lambda u, v, d: .4290 + .0100 * (1. - (1. - min(d / .08, 1.)) ** 2) - (crease(u, v, pulls) * min(1., d / .03) if fine else 0.), (11, 5)[lv], lods, four=quarters(plan), number=own("velvet", 4), sides=(lambda t, p: .0020 * rough(p.x, p.y, 14., 2.)) if fine else None, pucker=(.0020, 0.)[lv], seed=2.)
        cord(kit, "deck cord", cloth, [put(p.x, p.y, .3965) for p in inward(ground, -.0035)], .0042, (4, 3)[lv], Vector((0., 0., 1.)), lods, own("gimp", 0))

        def fitted(u, v, z):
            # Narrower behind, round in front, as the seat is.
            f = v / .456
            return u * (1. - .115 * (f + .5) * .9), v - .0420 * max(0., 1. - (u / .272) ** 2) * max(0., .5 - f) ** .8, z - .006 * max(0., min(1., z / .07)) * max(0., (-v - .10) / .13) ** 2

        cushion(kit, "seat cushion", cloth, lambda u, v, z: Vector((u, v - .0420, z + .4340)), (.5260, .4480, .0560), 42, lv, lods, own("seat cushion", 0), ((-.07, -.03, .10, .14, .016), (.075, -.03, .10, .14, .015), (0., .02, .15, .14, .006)), .0270,
                folds(260, 5, (-.12, -.14, .12, .10), (.12, .24), (.016, .026), (.0030, .0062), (60., 120.)) if fine else (), lumps=.0030, ear=.004, slack=.004, plump=.0070, roll=fitted)
        below(kit, -.280, .280, -.276, .255, .3520, lv, lods, 4., lambda y: .274 - .022 * (y + .276) / .531)
    for part in kit.parts:
        if not any(w in part.name for w in ("velvet", "gimp", "cushion", "cord")): part["fr_stands"] = True
    s.fits(kit, data)


def build_QueenAnneArmchair(kit): queen(kit)


def build_BergereChair(kit): bergere(kit, "A")
def build_BergereChair__B(kit): bergere(kit, "B")


def build(kit):
    """For gen_unreal_props.py, which asks Unity's script how heavy its model is."""
    bergere(kit, "A")
