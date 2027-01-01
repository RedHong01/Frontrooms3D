"""What seats are made of, for the Unreal build only: cushions with a sewn seam, a cord in it and the hollow that people left; moulded
shells; ribbed knobs; tape over a torn seam. The chairs themselves are in the other unreal_seats files.

A cushion is a loop of points that runs up its side, turns over the seam and goes on inwards, and a grid in the middle; one function gives the
height of every point, so a fold or a hollow crosses all of it. Each point knows how far it lies from the seam, and unreal_wear.py's channels
are filled from that, not measured: a soft thing has no edges to find.
"""
import math
import random

import bmesh
from mathutils import Matrix, Vector, noise

import unreal_wear
from unreal_shapes import tell
from unreal_wear import REACH


def use(kit):
    """unreal_wear.use, the channels of everything that was made here, and wood whose grain runs along its boards: the kit lays a picture with the
    grain along V, as only walnut has it. Comes after _seating_grain.install, which lays the turned parts."""
    unreal_wear.use(kit)
    before, lay = kit._apply_modifiers, kit._uv_metres

    def laid(obj):
        lay(obj)
        name = obj.data.materials[0].name if obj.data.materials else ""
        if name.startswith(("Prop_Wood", "Prop_Ply", "Prop_Pine")) and not name.startswith(unreal_wear.GRAIN_ON_V):
            for point in obj.data.uv_layers[0].data: point.uv = (point.uv[1], point.uv[0])

    kit._uv_metres = laid

    def applied(obj):
        marks = obj.data.attributes.get("seat_wear")
        pairs = [tuple(m.vector)[:2] for m in marks.data] if marks else None
        before(obj)
        if pairs is None: return
        mesh = obj.data
        layer = mesh.uv_layers["Wear"].data
        for loop in mesh.loops:
            a, b = pairs[loop.vertex_index]
            layer[loop.index].uv = (a, 1. - b)
        mesh.attributes.remove(mesh.attributes["seat_wear"])

    kit._apply_modifiers = applied
    return kit


class Skin:
    """Points that know their wear: metres to the nearest edge that sticks out, metres to the nearest fold or seam."""

    def __init__(self):
        self.mesh = bmesh.new()
        self.wear = self.mesh.verts.layers.float_vector.new("seat_wear")

    def point(self, at, outer=REACH, inner=REACH):
        vert = self.mesh.verts.new(at)
        vert[self.wear] = (max(0., min(REACH, outer)), max(0., min(REACH, inner)), 0.)
        return vert

    def face(self, *verts):
        once = []
        for v in verts:
            if v not in once: once.append(v)
        if len(once) > 2:
            try: self.mesh.faces.new(once)
            except ValueError: pass

    def band(self, a, b, closed=True):
        for i in range(len(a) if closed else len(a) - 1):
            j = (i + 1) % len(a)
            self.face(a[i], a[j], b[j], b[i])

    def made(self, kit, name, slot, lods="0", kind=None, number=None, turn=False, solid=False):
        if solid: bmesh.ops.recalc_face_normals(self.mesh, faces=self.mesh.faces[:])
        if turn: bmesh.ops.reverse_faces(self.mesh, faces=self.mesh.faces[:])
        return tell(kit._new_object(name, self.mesh, slot, "metres", "xz"), lods, kind, number, False)


# ---------------------------------------------------------------- outlines
def bowed(w0, w1, h, corners, bow=(0., 0., 0.), steps=14):
    """A four-sided outline with round corners, wider at one end: w0 below, w1 above, radii (right below, right above, left above, left below),
    and how far the lower edge, the sides and the upper edge bow out. Against the clock."""
    at = [Vector((w0 / 2., -h / 2.)), Vector((w1 / 2., h / 2.)), Vector((-w1 / 2., h / 2.)), Vector((-w0 / 2., -h / 2.))]
    out = []
    for k in range(4):
        p, a, b = at[k], (at[k - 1] - at[k]).normalized(), (at[(k + 1) % 4] - at[k]).normalized()
        half = a.angle(b) / 2.
        reach, mid = corners[k] / math.tan(half), p + (a + b).normalized() * corners[k] / math.sin(half)
        start, end = p + a * reach - mid, p + b * reach - mid
        first = math.atan2(start.y, start.x)
        turn = (math.atan2(end.y, end.x) - first) % (2. * math.pi)
        out += [(mid.x + corners[k] * math.cos(first + turn * i / steps), mid.y + corners[k] * math.sin(first + turn * i / steps)) for i in range(steps + 1)]
        q, r = Vector(out[-1]), at[(k + 1) % 4] + (p - at[(k + 1) % 4]).normalized() * (corners[(k + 1) % 4] / math.tan((at[(k + 2) % 4] - at[(k + 1) % 4]).angle(p - at[(k + 1) % 4]) / 2.))
        out += [tuple(q.lerp(r, i / 12.)) for i in range(1, 12)]
    w, low, side, high = max(w0, w1) / 2., bow[0], bow[1], bow[2]
    shape = []
    for x, y in out:
        across, along = min(1., abs(x) / w), min(1., abs(y) / (h / 2.))
        shape.append((x + math.copysign(side * (1. - along ** 2), x) * across, y + ((high if y > 0. else -low) * (1. - across ** 2)) * along))
    return shape


BEND = .075             # metres of straight edge that a turn of one radian is worth when points are dealt out


def even(outline, count):
    """The outline again with a quarter of the points on each of its sides, from corner to corner, beginning below on the left: closer where it turns."""
    out, n = [], count // 4
    for side in quarters(outline):
        ways = [(b - a) for a, b in zip(side, side[1:])]
        turns = [0.] + [a.angle(b, 0.) for a, b in zip(ways, ways[1:])] + [0.]
        worth = [way.length + BEND * (turns[k] + turns[k + 1]) / 2. for k, way in enumerate(ways)]
        step, k, gone = sum(worth) / n, 0, 0.
        for i in range(n):
            while k < len(worth) - 1 and gone + worth[k] <= i * step + 1e-9: gone, k = gone + worth[k], k + 1
            out.append(side[k].lerp(side[k + 1], max(0., min(1., (i * step - gone) / max(worth[k], 1e-9)))))
    return out


def inward(line, far):
    """Every point moved into the outline by far metres."""
    out = []
    for i, p in enumerate(line):
        a, b = line[i - 1], line[(i + 1) % len(line)]
        ahead = (b - a).normalized()
        out.append(p + Vector((-ahead.y, ahead.x)) * far)
    return out


def from_rim(point, line):
    best = 9.
    for a, b in zip(line, line[1:] + line[:1]):
        d = b - a
        t = max(0., min(1., (point - a).dot(d) / max(d.length_squared, 1e-12)))
        best = min(best, (point - a - d * t).length)
    return best


def quarters(outline):
    """An outline's four sides (below, right, above, left), cut where it turns its corners."""
    line = [Vector(p) for p in outline]
    w, h = max(abs(p.x) for p in line), max(abs(p.y) for p in line)
    at = [max(range(len(line)), key=lambda i: sx * line[i].x / w + sy * line[i].y / h) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    return [[line[(a + k) % len(line)] for k in range((b - a) % len(line) + 1)] for a, b in zip(at, at[1:] + at[:1])]


def along(line, shares):
    """Places on a line at shares of its length."""
    line = [Vector(p) for p in line]
    lengths = [(b - a).length for a, b in zip(line, line[1:])]
    total, out, k, gone = sum(lengths), [], 0, 0.
    for share in shares:
        want = share * total
        while k < len(lengths) - 1 and gone + lengths[k] < want: gone, k = gone + lengths[k], k + 1
        out.append(line[k].lerp(line[k + 1], max(0., min(1., (want - gone) / max(lengths[k], 1e-9)))))
    return out


def net(line, side, us=None, vs=None):
    """A grid of side x side cells inside a loop of 4 x side points, which lie at the shares us and vs of the sides."""
    low, right, high, left = line[:side + 1], line[side:2 * side + 1], line[2 * side:3 * side + 1][::-1], (line[3 * side:] + line[:1])[::-1]
    rows = []
    for j in range(side + 1):
        v, row = vs[j] if vs else j / side, []
        for i in range(side + 1):
            u = us[i] if us else i / side
            row.append(low[i] * (1. - v) + high[i] * v + left[j] * (1. - u) + right[j] * u
                       - low[0] * (1. - u) * (1. - v) - low[-1] * u * (1. - v) - high[0] * (1. - u) * v - high[-1] * u * v)
        rows.append(row)
    return rows


# ---------------------------------------------------------------- cushions and shells
def folds(seed, count, where, length=(.05, .14), width=(.006, .011), depth=(.0008, .0018), lean=(0., 180.)):
    """Creases in cloth: where (u0, v0, u1, v1) they lie, how they lean (degrees)."""
    dice, out = random.Random(seed), []
    for _ in range(count):
        a, half = math.radians(dice.uniform(*lean)), dice.uniform(*length) / 2.
        out.append((Vector((dice.uniform(where[0], where[2]), dice.uniform(where[1], where[3]))), Vector((math.cos(a), math.sin(a))), half, dice.uniform(*width), dice.uniform(*depth), dice.uniform(-.25, .25)))
    return out


FOLD = .0085             # metres: no fold is deeper


def crease(u, v, lines):
    """How deep the creases are at a point: a valley with a soft lip on either side."""
    deep, p = 0., Vector((u, v))
    for mid, way, half, width, depth, bend in lines:
        d = p - mid
        along = d.dot(way) / half
        if abs(along) >= 1.: continue
        off = (d.x * -way.y + d.y * way.x - bend * half * (1. - along * along)) / width
        if abs(off) < 3.: deep += depth * (1. - along * along) * (1. - .5 * off * off) * math.exp(-.5 * off * off)
    # Where several meet they do not add up to a hole.
    return FOLD * math.tanh(deep / FOLD)


def rough(x, y, scale, seed=0.):
    return noise.noise(Vector((x * scale + seed * 3.17, y * scale - seed * 1.31, seed * .77)))


def pad(kit, name, slot, place, line, side, insets, height, cells, lods="0", kind=None, number=None, sides=None, pucker=0., seed=1., marks=None, four=None):
    """A cushion or a shell. place(u, v, w) puts a point into the world. side: (how far in, how high, wear or None) from the foot to the seam.
    insets: how far in the loops of the upper face lie. height(u, v, d) of that face, d metres from the seam. line has 4 x cells points, or is a
    function of how far in that gives them.
    marks(d): the wear of the upper face, without it dirt beside the seam.
    four: the outline as its four sides instead of line, for shapes with corners: the grid itself is then dense along them."""
    skin, rings, us, vs = Skin(), [], None, None
    if four:
        def shares(a, b):
            size = sum((q - p).length for side_ in (a, b) for p, q in zip([Vector(x) for x in side_], [Vector(x) for x in side_[1:]])) / 2.
            near = [0.] + [d / size for d in insets]
            return near + [near[-1] + (1. - 2. * near[-1]) * k / cells for k in range(1, cells)] + [1. - x for x in near[::-1]]
        us, vs = shares(four[0], four[2]), shares(four[1], four[3])
        line = along(four[0], us)[:-1] + along(four[1], vs)[:-1] + along(four[2], us)[:-1] + along(four[3], vs)[:-1]
        cells, insets = cells + 2 * len(insets), ()
    loop_at = line if callable(line) else lambda d: inward(line, d) if d else line
    count = 4 * cells
    for inset, w, wear in side:
        loop = loop_at(inset)
        rings.append([skin.point(place(p.x, p.y, w + (sides(i / count, p) if sides else 0.)), *(wear or (REACH, REACH))) for i, p in enumerate(loop)])
    first = side[-1][0] if side else 0.
    seam = loop_at(first)
    within = (lambda d: loop_at(first + d)) if callable(line) else (lambda d: inward(seam, d) if d else seam)

    def top(p):
        d = from_rim(p, seam)
        w = height(p.x, p.y, d)
        if pucker and d < .05:
            # Cloth that was gathered into a seam lies in small waves beside it.
            turn = math.atan2(p.y, p.x)
            w -= pucker * math.exp(-d / .014) * (.5 + rough(math.cos(turn) * 2.2, math.sin(turn) * 2.2, 5.5, seed) + .6 * rough(math.cos(turn) * 2.2, math.sin(turn) * 2.2, 13., seed + 2.))
        return skin.point(place(p.x, p.y, w), *(marks(d) if marks else (REACH, d)))

    for inset in insets:
        rings.append([top(p) for p in within(inset)])
    for a, b in zip(rings, rings[1:]): skin.band(a, b)
    last = within(insets[-1] if insets else 0.)
    grid = net(last, cells, us, vs)
    rows = []
    for j, row in enumerate(grid):
        made = []
        for i, p in enumerate(row):
            k = i if j == 0 else cells + j if i == cells else 2 * cells + (cells - i) if j == cells else (4 * cells - j) % (4 * cells) if i == 0 else None
            made.append(rings[-1][k] if k is not None else top(p))
        rows.append(made)
    for a, b in zip(rows, rows[1:]): skin.band(a, b, closed=False)
    # A place may be mirrored; the cover looks outward all the same.
    o = Vector(place(0., 0., 0.))
    mirrored = (Vector(place(.01, 0., 0.)) - o).cross(Vector(place(0., .01, 0.)) - o).dot(Vector(place(0., 0., .01)) - o) < 0.
    return skin.made(kit, name, slot, lods, kind, number, turn=mirrored)


def cord(kit, name, slot, points, radius, sides, out, lods="0", number=None, seed=3.):
    """The cord that is sewn into a seam, a closed loop in a face that looks out: here thicker, there thinner, pale where it was rubbed."""
    skin, rows, count = Skin(), [], len(points)
    for i, p in enumerate(points):
        ahead = (points[(i + 1) % count] - points[i - 1]).normalized()
        side = ahead.cross(out).normalized()
        up = side.cross(ahead)
        r = radius * (1. + .14 * rough(p.x, p.y + p.z, 46., seed))
        rows.append([skin.point(p + r * (math.cos(a) * side + math.sin(a) * up), .0012 if math.sin(a) > -.3 else REACH, REACH) for a in (2. * math.pi * k / sides for k in range(sides))])
    for a, b in zip(rows, rows[1:] + rows[:1]): skin.band(a, b)
    return skin.made(kit, name, slot, lods, number=number, solid=True)


def mend(kit, put, height, outline, seam, mid, length, lv, lods, number, side=.0042, seed=2.):
    """Grey tape over a seam in front that gave way: it runs from the border over the cord on to the upper face, and its edges have come up a little.
    put, height: the cushion's own; seam: how high its seam lies; mid, length: where along the front, and half of how long."""
    skin, rows = Skin(), []
    # Down the border, round the cord, over the face: (how far in, how far over the seam or the face).
    line = ((-side, -.0340), (-side, -.0210), (-side - .0006, -.0080), (-side - .0008, .0006), (-side * .30, .0052), (.0060, None), (.0180, None), (.0340, None), (.0520, None))
    if lv: line = (line[0], *line[3:])
    m, n = (9, 3)[lv], len(line) - 1

    def front(u):
        # Where the outline runs in front of the sitter's knees at this place.
        return min(a.y + (b.y - a.y) * (u - a.x) / (b.x - a.x) for a, b in zip(outline, outline[1:] + outline[:1]) if min(a.x, b.x) <= u <= max(a.x, b.x) and abs(b.x - a.x) > 1e-7)

    for j, (t, over) in enumerate(line):
        row = []
        for i in range(m + 1):
            # It was torn off the roll: its ends are ragged.
            u = mid - length + 2. * length * i / m + (.0110 * rough(j * .37, i * .5, 3., seed) if i in (0, m) else .0020 * rough(j * .1, i * .1, 9., seed))
            far = t + (.0060 * rough(i * .41, 0., 3., seed + 2.) if j == n else 0.)
            loose = .0008 + .0016 * max(0., rough(u, t, 30., seed + 4.)) * (i in (0, m) or j == n)
            y = front(u)
            p = put(u, y + far - (loose if t < 0. else 0.), seam + over if over is not None else height(u, y + far, max(0., far - .002)) + .0034 * math.exp(-far / .006) + loose)
            row.append(skin.point(p, .0008 if min(i, m - i, j, n - j) == 0 else REACH, REACH))
        rows.append(row)
    for a, b in zip(rows, rows[1:]): skin.band(a, b, closed=False)
    o = Vector(put(0., 0., 0.))
    return skin.made(kit, "tape", unreal_wear.worn("Prop_PlasticGrey"), lods, number=number,
                     turn=(Vector(put(.01, 0., 0.)) - o).cross(Vector(put(0., .01, 0.)) - o).dot(Vector(put(0., 0., .01)) - o) < 0.)


# ---------------------------------------------------------------- hard parts
def solid(kit, name, slot, rings, lods="0", kind=None, number=None, wear=True):
    """A closed body from ring to ring."""
    mesh = bmesh.new()
    rows = [[mesh.verts.new(p) for p in ring] for ring in rings]
    for a, b in zip(rows, rows[1:]):
        for i in range(len(a)):
            j = (i + 1) % len(a)
            mesh.faces.new((a[i], a[j], b[j], b[i]))
    mesh.faces.new(rows[0])
    mesh.faces.new(rows[-1])
    bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces[:])
    return tell(kit._new_object(name, mesh, slot, "metres", "xz"), lods, kind, number, wear)


def turned(kit, name, slot, profile, sides, at=None, lods="0", kind=None, number=None, lobes=0, deep=0., wear=True, close=(True, True), loop=False):
    """Something turned on a lathe: profile (radius, height[, 1 where it is ribbed]). at: a matrix. lobes: ribs for the fingers, deep metres."""
    mesh, rows = bmesh.new(), []
    at = at or Matrix()
    for entry in profile:
        r, z = entry[:2]
        ribbed = entry[2] if len(entry) > 2 else 0.
        if r < 1e-5:
            rows.append([mesh.verts.new(at @ Vector((0., 0., z)))])
            continue
        rows.append([mesh.verts.new(at @ Vector(((r - ribbed * deep * (.5 - .5 * math.cos(lobes * a))) * math.cos(a), (r - ribbed * deep * (.5 - .5 * math.cos(lobes * a))) * math.sin(a), z)))
                     for a in (2. * math.pi * k / sides for k in range(sides))])
    for a, b in list(zip(rows, rows[1:])) + ([(rows[-1], rows[0])] if loop else []):
        for i in range(sides):
            j = (i + 1) % sides
            quad = [a[i % len(a)], a[j % len(a)], b[j % len(b)], b[i % len(b)]]
            once = [v for k, v in enumerate(quad) if v not in quad[:k]]
            if len(once) > 2: mesh.faces.new(once)
    if not loop:
        if close[0] and len(rows[0]) > 1: mesh.faces.new(rows[0][::-1])
        if close[1] and len(rows[-1]) > 1: mesh.faces.new(rows[-1])
    if loop or all(close): bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces[:])
    return tell(kit._new_object(name, mesh, slot, "metres", "xz"), lods, kind, number, wear)


def towards(origin, axis, about=None):
    """The matrix that puts a lathe's axis into a direction at a place."""
    axis = Vector(axis).normalized()
    side = Vector(about).normalized() if about else axis.orthogonal().normalized()
    side = (side - axis * side.dot(axis)).normalized()
    up = axis.cross(side)
    return Matrix.Translation(Vector(origin)) @ Matrix((side, up, axis)).transposed().to_4x4()


def bolt(kit, name, slot, origin, axis, size, lods="0", hex_=True, tall=None):
    """A screw's head: a hexagon with a round top, or a dome."""
    tall = tall or size * .55
    if hex_: profile = [(size * 1.32, 0.), (size * 1.32, size * .12), (size, size * .14), (size, tall * .82), (size * .86, tall)]
    else: profile = [(size, 0.), (size * .92, tall * .5), (size * .55, tall * .92), (0., tall)]
    return turned(kit, name, slot, profile, 6 if hex_ else 10, towards(origin, axis), lods, wear=False, close=(False, hex_))


def strip(kit, name, slot, path, section, lods="0", kind=None, number=None, across=(1., 0., 0.), wear=True):
    """A bar bent in one plane: section [(along across, out of the bend's outer side)] swept along path."""
    path, across = [Vector(p) for p in path], Vector(across)
    rings = []
    for i, p in enumerate(path):
        a = (p - path[i - 1]).normalized() if i else (path[1] - p).normalized()
        b = (path[i + 1] - p).normalized() if i < len(path) - 1 else a
        ahead = (a + b).normalized()
        out = ahead.cross(across).normalized() / max(.5, math.cos(a.angle(b, 0.) / 2.))
        rings.append([p + across * u + out * v for u, v in section])
    return solid(kit, name, slot, rings, lods, kind, number, wear)
