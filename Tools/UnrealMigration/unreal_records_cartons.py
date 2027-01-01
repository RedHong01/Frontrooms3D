"""The records boxes of the offices for the Unreal build only. Unity's are six clean faces with a print on them. These are the same boxes
after ten years under other boxes: walls that bulge, a fold above the floor, lids that sag, corners that were knocked in along a straight
crease, skirts that split at the corner and were taped up again, hand holes with a torn rim, files that show in them.

Every stack comes in three forms, a single box in four. FrontRoomsCartons.cpp picks one by the place. Size, origin and collision are
Unity's (Tools/Blender/frontrooms_kit/assets/_struct_l0.py); nothing is higher, and no bent skirt reaches over Unity's bounds by more than 8 mm. What is written and printed on a box
is the shader's (FrontRoomsCartonShader.h), which reads where a point lies on its board:

  UVMap  metres on the face, from its lower left corner as one looks at it
  Box    what kind of face it is (the numbers below), and the number of the box in the stack: half more where nothing stands on it,
         8 more on the end that looks away, 16 more on an end that wears a sticker
  Wear   metres from the nearest crease (below 0 in what was bent over); then, on a wall, metres below the skirt of its lid, and on
         everything that lies inside or under something, how much light gets there

Blender axes: x to the right as one looks at the printed end, the printed end at -y, z up. All of it is formula and seed, so every export
is the same.
"""
import json
import math
import random
from pathlib import Path

import bmesh
from mathutils import Matrix, Vector, noise

import kitlib

SMOOTH_ANGLE, REFINE = 24.0, False
CARD = "Prop_Cardboard_Box"
W, L, H, BOARD, SKIRT = .305, .381, .254, .004, .057         # as Unity: 12 x 15 x 10 in, a lid of 57 mm
LW, LL = W + .008, L + .008
HOLE = (.152, .169, .052, .016)                               # middle, half width and half height of the hand hole
END, SIDE, PLAIN, TOP, SKIRT_END, SKIRT_SIDE, EDGE, TAPE, STICKER, FOLDER, PAPER, INSIDE, END_FAR, MOVER, MOVER_TOP, FLAT, STRAP = range(17)
FOLD = .0036                                                  # the bend of a folded edge
FAR, OPEN = .2, 1.                                            # no crease and no lid near; nothing above it
kitlib.register_slot(CARD, (.62, .50, .33), .8)


def spread(length, *near):
    """Lines across a board, close together towards both ends, where corners fold."""
    half = [d for d in near if d < length / 2 - .004]
    return [0.] + half + [length / 2] + [length - d for d in reversed(half)] + [length]


class Skin:
    """The faces of one level, with where they lie on their board."""

    def __init__(self):
        self.mesh = bmesh.new()
        self.layers = [self.mesh.loops.layers.uv.new(name) for name in ("UVMap", "Box", "Wear")]

    def face(self, corners, kind, number):
        """corners: (vertex, (u, v), (crease, below)), against the clock as seen from outside."""
        if len({c[0] for c in corners}) < 3: return
        made = self.mesh.faces.new([c[0] for c in corners])
        for loop, (_, at, wear) in zip(made.loops, corners):
            # Unreal counts the second number of a pair from the other side, and keeps small ones to a tenth of a millimetre.
            for layer, (x, y) in zip(self.layers, (at, (kind, number), wear)): loop[layer].uv = (x, 1. - y)

    def sheet(self, place, us, vs, kind, number, at=None, wear=None, skip=None):
        """A board as a grid: place(u, v) is a point, u to the right and v up as seen from outside."""
        rows = [[self.mesh.verts.new(place(u, v)) for u in us] for v in vs]
        at, wear = at or (lambda u, v: (u, v)), wear or (lambda u, v: (FAR, FAR))
        info = [[(rows[j][i], at(u, v), wear(u, v)) for i, u in enumerate(us)] for j, v in enumerate(vs)]
        for j in range(len(vs) - 1):
            for i in range(len(us) - 1):
                if skip and skip((us[i] + us[i + 1]) / 2, (vs[j] + vs[j + 1]) / 2): continue
                self.face((info[j][i], info[j][i + 1], info[j + 1][i + 1], info[j + 1][i]), kind, number)
        return info


def offset(place, u, v, lift, step=.002):
    """A point a little above a board."""
    across, up = place(u + step, v) - place(u - step, v), place(u, v + step) - place(u, v - step)
    return place(u, v) + across.cross(up).normalized() * lift


class Carton:
    """One box: where it stands, and what happened to it."""

    def __init__(self, number, place, hand, load=0., lid=True, size=(W, L, H), yaw_lid=None, lift=0., knocks=(), splits=(), dents=(), corners=(), lean=(0., 0.), bare=False, labelled=False):
        self.number, self.place, self.load, self.has_lid = number, place, load, lid
        self.w, self.l, self.h = size
        self.seed = hand.uniform(0., 90.)
        self.bulge = .0012 + .0075 * load + hand.uniform(0., .0015)
        self.foot = .0008 + .0042 * load * hand.uniform(.6, 1.3)
        self.squash = .006 + .020 * load + max(0., abs(lift) - .0005) / self.h       # so that a lid that stands up stays below Unity's top
        self.tilt = (hand.uniform(-.010, .010) * (.3 + load), hand.uniform(-.008, .008) * (.3 + load))
        self.lean = lean
        self.sag = hand.uniform(.0015, .0035) + .004 * load
        self.flare = hand.uniform(.0006, .0022)
        self.knocks, self.splits, self.dents, self.corners = knocks, splits, dents, corners
        self.bare = bare                                      # nothing stands on it
        self.labelled = labelled                              # somebody stuck the words on, so nobody wrote them on the board
        turn = math.radians(hand.uniform(-.5, .5) if yaw_lid is None else yaw_lid)
        self.crown = Matrix.Translation((lean[0], lean[1], self.h * (1. - self.squash))) @ Matrix.Rotation(-self.tilt[1], 4, "X") @ Matrix.Rotation(self.tilt[0], 4, "Y")
        # The lid lies on the walls; where it does not sit, it is up at one end.
        self.cap = self.crown @ Matrix.Translation((hand.uniform(-.0015, .0015), hand.uniform(-.0015, .0015), BOARD)) @ Matrix.Rotation(turn, 4, "Z")
        if lift: self.cap = self.cap @ Matrix.Translation((0., -LL / 2., 0.)) @ Matrix.Rotation(-lift / LL, 4, "X") @ Matrix.Translation((0., LL / 2., 0.)) if lift < 0. else \
            self.cap @ Matrix.Translation((0., LL / 2., 0.)) @ Matrix.Rotation(-lift / LL, 4, "X") @ Matrix.Translation((0., -LL / 2., 0.))
        self.mark = number + (.5 if bare else 0.)

    def above(self, dx, dy, yaw):
        """Where the next box stands."""
        return self.place @ self.crown @ Matrix.Translation((dx, dy, BOARD - .0006)) @ Matrix.Rotation(math.radians(yaw), 4, "Z")

    # ------------------------------------------------------------ what a new box's points became
    def body(self, x, y, z):
        hx, hy = self.w / 2., self.l / 2.
        sx, sy, t = x / hx, y / hy, min(1., max(0., z / self.h))
        ox, oy = math.copysign(min(1., abs(sx)) ** 8, sx), math.copysign(min(1., abs(sy)) ** 8, sy)
        out = Vector((x, y, z))
        belly = math.sin(math.pi * t) ** .8
        out.x += self.bulge * ox * belly * max(0., 1. - sy * sy)
        out.y += self.bulge * .62 * oy * belly * max(0., 1. - sx * sx)
        # The load folds the walls out just above what the box stands on.
        foot = self.foot * max(0., 1. - abs(z - .017) / .014)
        out.x += foot * ox * (.55 + .9 * noise.noise(Vector((3., y * 11., self.seed))))
        out.y += foot * oy * (.55 + .9 * noise.noise(Vector((x * 11., 3., self.seed))))
        # Board is never flat.
        soft = Vector((x * 15., y * 15., z * 15. + self.seed))
        out.x += .0011 * ox * noise.noise(soft)
        out.y += .0011 * oy * noise.noise(soft + Vector((7., 3., 5.)))
        for wall, u, v, reach, deep in self.dents:
            px, py = self.on(wall, u)
            normal = ((0., -1.), (1., 0.), (0., 1.), (-1., 0.))[wall]
            if (x - px) * normal[0] + (y - py) * normal[1] < -.004: continue
            along = (x - px) * -normal[1] + (y - py) * normal[0]
            k = max(0., 1. - math.hypot(along, (z - v) * 1.2) / reach)
            out.x -= normal[0] * deep * k * (2. - k)
            out.y -= normal[1] * deep * k * (2. - k)
        for cx, cy, deep, reach in self.corners:
            k = max(0., 1. - (abs(x - cx * hx) + abs(y - cy * hy) + z) / reach)
            out += Vector((-cx * deep * .75 * k, -cy * deep * .75 * k, deep * .8 * k))
        out.z = out.z * (1. - self.squash)
        out.x += t * self.lean[0]
        out.y += t * self.lean[1]
        out.z += t * (-self.tilt[0] * x - self.tilt[1] * y)
        return self.place @ out

    def lid(self, x, y, z, side=None, along=0.):
        """z is 0 at its top and -SKIRT at its foot. side, along: the skirt it belongs to and how far on it, for what only one skirt does."""
        hx, hy = LW / 2., LL / 2.
        sx, sy, down = x / hx, y / hy, min(1., max(0., -z / SKIRT))
        out = Vector((x, y, z))
        out.z -= self.sag * max(0., 1. - sx * sx) * max(0., 1. - sy * sy) * (.8 + .8 * noise.noise(Vector((x * 9., y * 9., self.seed + 4.))))
        out.z += .0007 * noise.noise(Vector((x * 17., y * 17., self.seed + 9.))) * (1. - down)
        for cx, cy, deep, reach in self.knocks:
            k = max(0., 1. - (abs(x - cx * hx) + abs(y - cy * hy)) / reach)
            out.z -= deep * k
            # The skirt below it has to give way too: it folds out along a line, more on one side than on the other.
            fold = min(down / .51, (1. - down) / .49) * deep * .85 * k
            out.x += cx * fold * (abs(sx) > .9) * (1. if cx == cy else .45)
            out.y += cy * fold * (abs(sy) > .9) * (.45 if cx == cy else 1.)
        if side is not None:
            length = LW if side % 2 == 0 else LL
            normal = Vector(((0., -1., 0.), (1., 0., 0.), (0., 1., 0.), (-1., 0., 0.))[side])
            out += normal * down * self.flare * (1. + 1.4 * noise.noise(Vector((along * 8., side * 5., self.seed))))
            for corner, wide in self.splits:
                # Corner k lies at the end of skirt k and at the start of the next.
                d = length - along if corner == side else along if (corner + 1) % 4 == side else None
                if d is not None: out += normal * down * wide * max(0., 1. - d / .105) ** 1.5
        return self.place @ self.cap @ out

    def on(self, wall, u, lid=False):
        w, l = (LW, LL) if lid else (self.w, self.l)
        length, back = (w, l)[wall % 2], 0.
        # Board folds round a corner; each wall has half of the bend.
        near = min(u, length - u)
        if near < FOLD:
            a = math.radians(45.) * (1. - max(0., near) / FOLD)
            back, near = FOLD * (1. - math.cos(a)), FOLD * (1. - math.sin(a))
            u = near if u < length / 2. else length - near
        return ((-w / 2. + u, -l / 2. + back), (w / 2. - back, -l / 2. + u), (w / 2. - u, l / 2. - back), (-w / 2. + back, l / 2. - u))[wall]

    def wall(self, k):
        return lambda u, z: self.body(*self.on(k, u), z)

    def skirt(self, k, inward=0.):
        """s is metres above the foot; the last bit of it bends over onto the top."""
        bend = .0028

        def at(u, s):
            x, y = self.on(k, u, True)
            over = max(0., s - (SKIRT - bend)) / bend * math.pi / 2.
            back = bend * (1. - math.cos(over)) + inward
            x, y = x - (0., 1., 0., -1.)[k] * back, y - (-1., 0., 1., 0.)[k] * back
            z = -SKIRT + min(s, SKIRT - bend) + bend * math.sin(over)
            return self.lid(x, y, min(0., z), k, u)
        return at

    def roof(self, x, y):
        return self.lid(x, y, 0.)

    def crease(self, x, y):
        """Metres from the fold of a corner that was knocked in."""
        return min([FAR] + [abs(x - cx * LW / 2.) + abs(y - cy * LL / 2.) - reach for cx, cy, _, reach in self.knocks])

    def foot_crease(self, x, y, z):
        return min([FAR] + [abs(x - cx * self.w / 2.) + abs(y - cy * self.l / 2.) + z - reach for cx, cy, _, reach in self.corners])

    # ------------------------------------------------------------ its boards
    def build(self, skin, lv, hand, hole=True):
        below = (lambda z: self.h - (SKIRT - BOARD) - z) if self.has_lid else (lambda z: FAR)
        cu, cv, hw, hh = HOLE
        for k in range(4):
            end = k % 2 == 0
            length = self.w if end else self.l
            rows = ([0., .006, .017, .030, .055, .095, .130, cv - hh - .007, cv, cv + hh + .007, .222, self.h], [0., .017, .030, .095, .160, self.h], [0., self.h])[lv]
            lines = (spread(length, .0018, .0036, .012, .026, .048, .080), spread(length, .0036, .022, .070), [0., length])[lv]
            if lv == 0 and end: lines = sorted(set([0., .0018, .0036, .012, .026, .048, .075, cu - hw - .007, cu - .030, cu, cu + .030, cu + hw + .007, length - .075, length - .048, length - .026, length - .012, length - .0036, length - .0018, length]))
            place = self.wall(k)
            cut = (lambda u, v: abs(u - cu) < hw + .007 and abs(v - cv) < hh + .007) if lv == 0 and end and hole else None
            wear = lambda u, v, k=k: (self.foot_crease(*self.on(k, u), v) if lv < 2 else FAR, below(v))
            mark = self.mark + (8. if k > 1 else 0.) + (16. if k == 0 and self.labelled else 0.)
            info = skin.sheet(place, lines, rows, (END if cut else END_FAR) if end else SIDE, mark, wear=wear, skip=cut)
            if cut: self.hand_hole(skin, place, info, lines, rows, wear, hand, mark)
        if not self.has_lid:
            self.rim(skin, lv)
            return
        over = lambda x, y: (self.crease(x - LW / 2., y - LL / 2.) if lv < 2 else FAR, FAR)
        bend = .0028
        xs = (spread(LW, bend, .012, .024, .038, .056, .085), spread(LW, bend, .030, .070), [bend, LW - bend])[lv]
        ys = (spread(LL, bend, .012, .024, .038, .056, .085, .130), spread(LL, bend, .030, .070, .130), [bend, LL - bend])[lv]
        if lv < 2: xs, ys = xs[1:-1], ys[1:-1]
        skin.sheet(lambda x, y: self.roof(x - LW / 2., y - LL / 2.), xs, ys, TOP, self.mark, wear=over)
        for k in range(4):
            length = LW if k % 2 == 0 else LL
            kind = SKIRT_END if k % 2 == 0 else SKIRT_SIDE
            rows = ([0., .010, .028, .046, SKIRT - bend, SKIRT - bend * .5, SKIRT], [0., .028, SKIRT - bend, SKIRT], [0., SKIRT])[lv]
            lines = (spread(length, .0018, .0036, .012, .024, .038, .056, .085), spread(length, .0036, .030, .070), [0., length])[lv]
            wear = lambda u, v, k=k: (self.crease(*self.on(k, u, True)) if lv < 2 else FAR, FAR)
            skin.sheet(self.skirt(k), lines, rows, kind, self.mark + (8. if k > 1 else 0.), wear=wear)
            if lv == 2: continue
            # The board's cut edge below, its end at each corner, and its inside where the corner is open.
            outer, inner, thick = self.skirt(k), self.skirt(k, BOARD * .8), BOARD * .8
            skin.sheet(lambda u, v: inner(u, 0.).lerp(outer(u, 0.), v / thick), lines, [0., thick], EDGE, self.mark, wear=lambda u, v: (FAR, .55))
            if lv == 0 or self.splits:
                skin.sheet(lambda u, v: outer(length, v).lerp(inner(length, v), u / thick), [0., thick], rows[:-2], EDGE, self.mark, at=lambda u, v: (v, u), wear=lambda u, v: (FAR, .8))
                skin.sheet(lambda u, v: inner(0., v).lerp(outer(0., v), u / thick), [0., thick], rows[:-2], EDGE, self.mark, at=lambda u, v: (v, u), wear=lambda u, v: (FAR, .8))
                skin.sheet(lambda u, v: inner(length - u, v), lines, [0., SKIRT - bend], INSIDE, self.mark, wear=lambda u, v: (FAR, .35))

    def hand_hole(self, skin, place, info, lines, rows, wear, hand, mark):
        """A die cut the grip, hands tore its rim, and the flap hangs inside or is gone."""
        cu, cv, hw, hh = HOLE
        rim = []
        i0, i1 = lines.index(cu - hw - .007), lines.index(cu + hw + .007)
        j0, j1 = rows.index(cv - hh - .007), rows.index(cv + hh + .007)
        rim += [info[j0][i] for i in range(i0, i1)] + [info[j][i1] for j in range(j0, j1)] + [info[j1][i] for i in range(i1, i0, -1)] + [info[j][i0] for j in range(j1, j0, -1)]
        shape, n, torn = [], 7, hand.random()
        for middle, start in ((cu + hw - hh, -90.), (cu - hw + hh, 90.)):
            for k in range(n + 1):
                a = math.radians(start + 180. * k / n)
                shape.append([middle + hh * math.cos(a), cv + hh * math.sin(a)])
        # Against the clock from the lower right; points along the straight edges too, because that is where it tore.
        low = [[cu - hw + hh + (2. * hw - 2. * hh) * k / 7., cv - hh] for k in range(1, 7)]
        high = [[cu + hw - hh - (2. * hw - 2. * hh) * k / 7., cv + hh] for k in range(1, 7)]
        shape = shape[:n + 1] + high + shape[n + 1:] + low
        for p in shape:
            p[1] += .0011 * noise.noise(Vector((p[0] * 130., p[1] * 40., self.seed))) - (.0022 * torn * max(0., noise.noise(Vector((p[0] * 60., 2., self.seed)))) if p[1] < cv else 0.)
        ring = [(skin.mesh.verts.new(place(u, v)), (u, v), wear(u, v)) for u, v in shape]
        angle = lambda c: math.atan2((c[1][1] - cv) * hw / hh, c[1][0] - cu)
        outer, inner = sorted(rim, key=angle), sorted(ring, key=angle)
        a = b = 0
        full = 2. * math.pi
        while a < len(outer) or b < len(inner):
            turn_a = angle(outer[(a + 1) % len(outer)]) + full * ((a + 1) // len(outer))
            turn_b = angle(inner[(b + 1) % len(inner)]) + full * ((b + 1) // len(inner))
            o, i = outer[a % len(outer)], inner[b % len(inner)]
            if b >= len(inner) or (a < len(outer) and turn_a < turn_b):
                skin.face((i, o, outer[(a + 1) % len(outer)]), END, mark)
                a += 1
            else:
                skin.face((i, o, inner[(b + 1) % len(inner)]), END, mark)
                b += 1
        inside = lambda u, v, deep: offset(place, u, v, -deep)
        far = 0.
        for (u0, v0), (u1, v1) in zip(shape, shape[1:] + shape[:1]):
            far += math.hypot(u1 - u0, v1 - v0)
            corners = [(u0, v0, 0.), (u0, v0, BOARD), (u1, v1, BOARD), (u1, v1, 0.)]
            skin.face([(skin.mesh.verts.new(inside(*c)), (far, c[2]), (FAR, .6)) for c in corners], EDGE, self.mark)
        if torn < .7:
            swing = math.radians(hand.uniform(28., 62.))
            drop = lambda u, v: inside(u, cv + hh - (cv + hh - v) * math.cos(swing), .003 + (cv + hh - v) * math.sin(swing))
            middle = (skin.mesh.verts.new(drop(cu, cv)), (cu, cv), (FAR, FAR))
            leaf = [(skin.mesh.verts.new(drop(u, v)), (u, v), (FAR, FAR)) for u, v in shape]
            for p, q in zip(leaf, leaf[1:] + leaf[:1]): skin.face((middle, p, q), PLAIN, self.mark)
        # The first folder behind it, and dark board all round, so that nothing shows through.
        deep, u0, u1, v0, v1 = hand.uniform(.020, .032), cu - hw - .018, cu + hw + .018, cv - hh - .030, cv + hh + .016
        corner = lambda u, v, d: (skin.mesh.verts.new(inside(u, v, d)), (u, v), (FAR, .22))
        lean = .010
        skin.face([corner(u0, v0, deep), corner(u1, v0, deep), corner(u1, v1, deep + lean), corner(u0, v1, deep + lean)], FOLDER, self.mark)
        for (ua, va), (ub, vb) in (((u0, v0), (u1, v0)), ((u1, v0), (u1, v1)), ((u1, v1), (u0, v1)), ((u0, v1), (u0, v0))):
            back = lambda v: deep + (lean if v == v1 else 0.)
            skin.face([corner(ua, va, BOARD), corner(ub, vb, BOARD), corner(ub, vb, back(vb)), corner(ua, va, back(va))], INSIDE, self.mark)

    def rim(self, skin, lv):
        """An open box: the cut edge of its walls, and their insides."""
        for k in range(4):
            length = self.w if k % 2 == 0 else self.l
            lines = (spread(length, .005, .030, .080), [0., length], [0., length])[lv]
            outer = self.wall(k)
            shrink = lambda u: BOARD + (length - 2. * BOARD) * u / length
            inner = lambda u, z: offset(outer, shrink(u), min(z, self.h - .002), -BOARD) + (outer(shrink(u), z) - outer(shrink(u), min(z, self.h - .002)))
            skin.sheet(lambda u, v: outer(u, self.h).lerp(inner(u, self.h), v / BOARD), lines, [0., BOARD], EDGE, self.mark, wear=lambda u, v: (FAR, OPEN))
            skin.sheet(lambda u, v: inner(length - u, v), lines, ([.03, .12, .20, self.h], [.03, self.h], [.1, self.h])[lv], INSIDE, self.mark, wear=lambda u, v: (FAR, max(.25, 1. - 5. * (self.h - v))))


# ---------------------------------------------------------------- what people stuck on
def strip(skin, steps, width, number, lv, hand, torn=(True, True), kind=TAPE):
    """Packing tape. steps: functions from a place across the tape to a point; it lies a hair above what it holds."""
    across = [-width / 2. + width * k / (6, 2, 1)[lv] for k in range((7, 3, 2)[lv])]
    middle = [step(0.) for step in steps]
    far = [0.]
    for a, b in zip(middle, middle[1:]): far.append(far[-1] + (b - a).length)
    rows = []
    for j, step in enumerate(steps):
        row = []
        for t in across:
            p = step(t)
            if lv == 0 and ((j == 0 and torn[0]) or (j == len(steps) - 1 and torn[1])):
                other = steps[1](t) if j == 0 else steps[-2](t)
                p = p.lerp(other, .18 * hand.random())
            row.append((skin.mesh.verts.new(p), (t + width / 2., far[j]), (FAR, min(far[j], 9.))))
        rows.append(row)
    for a, b in zip(rows, rows[1:]):
        for i in range(len(across) - 1): skin.face((a[i], a[i + 1], b[i + 1], b[i]), kind, number)


def over_lid(skin, box, where, width, lv, hand, reach=(.05, .05), lengthwise=False):
    """From one wall up over the lid and down the other side."""
    lift = .0005
    sides = (0, 2) if lengthwise else (3, 1)
    steps = []
    size = (LW, LL, box.w, box.l) if lengthwise else (LL, LW, box.l, box.w)
    foot = box.h - (SKIRT - BOARD)

    def along(k, t, lid):
        # The same place seen on both sides: one counts from the left, the other from the right.
        length = size[0] if lid else size[2]
        c = where + t
        return length / 2. + (c if k in (0, 1) else -c)
    n = (4, 2, 1)[lv]
    first, last = sides
    for k in range(n + 1): steps.append(lambda t, z=foot - reach[0] + (reach[0] - .010) * k / n: offset(box.wall(first), along(first, t, False), z, lift))
    for s in ([.0, .020, .040, SKIRT - .003] if lv < 2 else [.0, SKIRT - .003]): steps.append(lambda t, s=s: offset(box.skirt(first), along(first, t, True), max(.003, s), lift))
    m = (9, 4, 1)[lv]
    span = size[1] - .006
    for k in range(m + 1):
        q = -span / 2. + span * k / m
        steps.append((lambda t, q=q: offset(lambda a, b: box.roof(a, b), where + t, q, lift)) if lengthwise else (lambda t, q=q: offset(lambda a, b: box.roof(a, b), q, where + t, lift)))
    for s in ([SKIRT - .003, .040, .020, .0] if lv < 2 else [SKIRT - .003, .0]): steps.append(lambda t, s=s: offset(box.skirt(last), along(last, t, True), max(.003, s), lift))
    for k in range(n + 1): steps.append(lambda t, z=foot - .010 - (reach[1] - .010) * k / n: offset(box.wall(last), along(last, t, False), z, lift))
    # Seen from above the strip runs the other way round than its width counts.
    strip(skin, steps if lengthwise else [lambda t, s=s: s(-t) for s in steps], width, box.mark, lv, hand)


def patch(skin, box, corner, height, width, lv, hand, reach=(.062, .050), low=0.):
    """A strip round a corner of the lid's skirt, over the split. Corner k lies at the end of skirt k."""
    after = (corner + 1) % 4
    length = LW if corner % 2 == 0 else LL
    a, b = box.skirt(corner), box.skirt(after)
    n = (4, 2, 1)[lv]
    clip = lambda s: min(SKIRT - .0035, max(.002, s))
    steps = [lambda t, u=length - reach[0] + (reach[0] - .0015) * k / n: offset(a, u, clip(height + t), .0006) for k in range(n + 1)]
    steps += [lambda t, u=.0015 + (reach[1] - .0015) * k / n: offset(b, u, clip(height + t + low), .0006) for k in range(n + 1)]
    strip(skin, [lambda t, s=s: s(-t) for s in steps], width, box.mark, lv, hand)


def sticker(skin, place, u, v, width, height, turn, number, lv, curl=.0035):
    """A paper label: flat, but for one corner that has let go."""
    c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    n, m = ((6, 4), (2, 2), (1, 1))[lv]
    at = lambda a, b: (u + (a - width / 2.) * c - (b - height / 2.) * s, v + (a - width / 2.) * s + (b - height / 2.) * c)
    lift = lambda a, b: .0004 + curl * max(0., (a / width + b / height) / 2. - .62) ** 1.5 * 4.
    skin.sheet(lambda a, b: offset(place, *at(a, b), lift(a, b)), [width * k / n for k in range(n + 1)], [height * k / m for k in range(m + 1)], STICKER, number)


def sheet_out(skin, box, u, lv, hand, wide=.09, out=.022):
    """The corner of a page that the lid caught."""
    if lv == 2: return
    foot = box.h - (SKIRT - BOARD)
    place, lean = box.wall(0), hand.uniform(-.25, .25)
    skin.sheet(lambda a, b: offset(place, u + a + b * lean, foot + .012 - b, .0016 + .10 * max(0., b - .012) * (.4 + a / wide) + .0015 * math.sin(a * 60.)), [wide * k / 4 for k in range(4, -1, -1)][::-1],
               [(.012 + out * (1. - .5 * 0)) * k / 3 for k in range(3, -1, -1)], PAPER, box.mark, at=lambda a, b: (a, .3 - b))


# ---------------------------------------------------------------- what is in an open one
def folders(skin, box, lv, hand, first=-.172, last=.168, lean=(-4., 3.), raised=None, loose=1.):
    """Manila folders from front to back, each a leaf with a tab, a leaf in front of it and the papers between them."""
    wide, top = .290, .2240
    y, k = first, 0
    while y < last:
        thick = hand.uniform(.004, .015) * loose
        cut, high = k % 3 if hand.random() < .8 else hand.randrange(3), top + hand.uniform(-.005, .004) + (.018 if raised == k else 0.)
        angle = math.radians(hand.uniform(*lean))
        shift = hand.uniform(-.003, .003)

        def at(x, z, back, y=y, angle=angle, shift=shift):
            # The pack stands on the floor of the box and leans from there.
            return box.place @ Vector((x + shift, y + back * math.cos(angle) + z * math.sin(angle), z * math.cos(angle) - back * math.sin(angle)))
        low = top - .075
        tab0, tab1 = -wide / 2. + .012 + cut * (wide - .024) / 3., -wide / 2. + .012 + (cut + 1) * (wide - .024) / 3.
        line = [(-wide / 2., low), (wide / 2., low), (wide / 2., high - .004), (wide / 2. - .004, high), (tab1, high), (tab1 - .004, high + .0115), (tab0 + .004, high + .0115), (tab0, high), (-wide / 2. + .004, high), (-wide / 2., high - .004)]
        if lv: line = [line[0], line[1], (wide / 2., high), (tab1, high), (tab1, high + .0115), (tab0, high + .0115), (tab0, high), (-wide / 2., high)]
        for back, turned in ((thick, False), (thick + .0007, True)):
            if turned and lv: continue
            corners = [(skin.mesh.verts.new(at(x, z, back)), (x + wide / 2., z - high), (FAR, min(OPEN, .12 + 11. * max(0., z - low)))) for x, z in line]
            skin.face(corners[::-1] if turned else corners, FOLDER, k % 7)
        for (x0, z0), (x1, z1) in zip(line[2:], line[3:]):
            quad = [(skin.mesh.verts.new(at(x, z, b)), (x + wide / 2., z - high), (FAR, OPEN)) for x, z, b in ((x1, z1, thick), (x0, z0, thick), (x0, z0, thick + .0007), (x1, z1, thick + .0007))]
            skin.face(quad[::-1], FOLDER, k % 7)
        front = high - .012 - hand.uniform(0., .004)
        quad = [(skin.mesh.verts.new(at(x, z, 0.)), (x + wide / 2., z - high), (FAR, min(OPEN, .12 + 11. * max(0., z - low)))) for x, z in ((-wide / 2., low), (wide / 2., low), (wide / 2., front), (-wide / 2., front))]
        skin.face(quad, FOLDER, k % 7)
        if thick > .003:
            page = front - hand.uniform(.001, .006)
            quad = [(skin.mesh.verts.new(at(x, page + (0. if b < thick / 2. else hand.uniform(-.002, .003)), b)), (x + wide / 2., b), (FAR, .8)) for x, b in ((-wide / 2. + .006, .0006), (wide / 2. - .006, .0006), (wide / 2. - .006, thick - .0004), (-wide / 2. + .006, thick - .0004))]
            skin.face(quad, PAPER, k % 7)
        y += thick + .0015 + (hand.uniform(0., .004) if hand.random() < .2 else 0.)
        k += 1


def lid_beside(skin, box, pose, lv):
    """The lid, set down upside down: its inside, its skirts standing up."""
    flip = pose @ Matrix.Rotation(math.pi, 4, "Y")
    other = Carton(1, flip, random.Random(77), bare=False, knocks=((1, -1, .008, .045),), splits=((2, .007),))
    other.cap = Matrix.Identity(4)
    bend, thick = .0028, BOARD * .8
    for k in range(4):
        length = LW if k % 2 == 0 else LL
        lines = (spread(length, .012, .030, .056), spread(length, .040), [0., length])[lv]
        rows = ([0., .028, SKIRT - bend, SKIRT], [0., SKIRT], [0., SKIRT])[lv]
        outer, inner = other.skirt(k), other.skirt(k, thick)
        crease = lambda u, v, k=k: (other.crease(*other.on(k, u, True)) if lv < 2 else FAR, FAR)
        skin.sheet(outer, lines, rows, SKIRT_END if k % 2 == 0 else SKIRT_SIDE, 1., wear=crease)
        skin.sheet(lambda u, v: inner(u, 0.).lerp(outer(u, 0.), v / thick), lines, [0., thick], EDGE, 1., wear=lambda u, v: (FAR, OPEN))
        skin.sheet(lambda u, v: inner(length - u, v), lines, [0., SKIRT - bend], INSIDE, 1., wear=lambda u, v: (FAR, .95 - 6. * v))
        if lv < 2:
            skin.sheet(lambda u, v: outer(length, v).lerp(inner(length, v), u / thick), [0., thick], rows[:-1], EDGE, 1., at=lambda u, v: (v, u), wear=lambda u, v: (FAR, OPEN))
            skin.sheet(lambda u, v: inner(0., v).lerp(outer(0., v), u / thick), [0., thick], rows[:-1], EDGE, 1., at=lambda u, v: (v, u), wear=lambda u, v: (FAR, OPEN))
    xs, ys = (spread(LW, .004, .030, .080), [.004, LW - .004], [.004, LW - .004])[lv], (spread(LL, .004, .030, .080, .140), [.004, LL - .004], [.004, LL - .004])[lv]
    if lv == 0: xs, ys = xs[1:-1], ys[1:-1]
    skin.sheet(lambda u, v: other.lid(LW / 2. - u, v - LL / 2., 0.) + flip.to_3x3() @ Vector((0., 0., -thick)), xs, ys, INSIDE, 1., wear=lambda u, v: (FAR, .55 + 4.5 * min(.1, u, v, LW - u, LL - v)))


# ---------------------------------------------------------------- the forms
def column(hand, x, count, steps, first=0, load=.34, **marks):
    """Boxes on each other. steps: how far each was set off the one below (x, y, degrees); marks: what happened to box k."""
    out, place = [], Matrix.Translation((x, 0., 0.)) @ Matrix.Rotation(math.radians(steps[0][2]), 4, "Z") @ Matrix.Translation((steps[0][0], steps[0][1], 0.))
    for k in range(count):
        box = Carton(first + k, place, hand, load=min(1., load * (count - 1 - k)), bare=k == count - 1, **marks.get(f"box{k}", {}))
        out.append(box)
        if k + 1 < count: place = box.above(*steps[k + 1])
    return out


def assemble(kit, name, make):
    """Three levels of the same boxes. make(hand) gives the boxes and a function that sticks things on them."""
    skins = []
    for lv in range(3):
        skin, hand = Skin(), random.Random(name)
        boxes, extras = make(hand)
        for box in boxes: box.build(skin, lv, random.Random(f"{name} {box.number}"))
        extras(skin, lv, random.Random(name + " extras"))
        skins.append(skin)
    dress(kit, name, skins)


def dress(kit, name, skins):
    """Collision, tags and distances as Unity's model has them, and the whole stack moved by a few millimetres to lie within its bounds."""
    base = name.split("__")[0]
    data = json.loads((Path(kitlib.__file__).resolve().parents[3] / "Assets/Resources/Props/Models" / (base + ".json")).read_text(encoding="utf-8"))
    low, high = data["boundsMin"], data["boundsMax"]
    move = Vector()
    for axis, (least, most) in enumerate(((-high[0], -low[0]), (-high[2], -low[2]), (low[1], high[1]))):
        at = [v.co[axis] for skin in skins for v in skin.mesh.verts]
        # Unity's bounds are its new lids to the millimetre, and the layout leaves 8 cm beside a stack and 3 cm behind it.
        slack = .0075 if axis < 2 else 0.
        under, over = least - slack - min(at), max(at) - most - slack
        if under + over > 1e-4: raise SystemExit(f"{name} is {(under + over) * 1000:.1f} mm too long on axis {axis}")
        move[axis] = under if under > 0. else -over if over > 0. else 0.
    for lv, skin in enumerate(skins):
        skin.mesh.transform(Matrix.Translation(move))
        kit._new_object(f"boxes {lv}", skin.mesh, CARD, "keep", "xz")["fr_lods"] = str(lv)
    for box in data["colliders"]: kit.collider([-box["centre"][0], -box["centre"][2], box["centre"][1]], [box["size"][0], box["size"][2], box["size"][1]])
    if not data["colliders"]: kit.no_collider()
    kit.tag(*data["tags"])
    for key in ("lodDistances", "lodBudget", "lodHandBuilt", "structures"):
        if key in data: kit.meta[key] = data[key]


def nothing(skin, lv, hand):
    pass


def stack3(form):
    def make(hand):
        if form == "A":
            boxes = column(hand, 0., 3, ((0., 0., 0.), (.005, -.004, 1.5), (-.004, .006, -2.1)),
                           box0=dict(knocks=((1, -1, .012, .060),), dents=((0, .07, .05, .060, .004), (1, .25, .10, .080, .005))),
                           box1=dict(splits=((3, .013),), dents=((0, .24, .09, .050, .003),), yaw_lid=-.7),
                           box2=dict(knocks=((-1, -1, .009, .048), (1, 1, .012, .07)), dents=((3, .2, .12, .07, .005),), yaw_lid=.9))

            def extras(skin, lv, hand):
                patch(skin, boxes[1], 0, .026, .046, lv, hand)
                sticker(skin, boxes[0].skirt(0), .205, .029, .098, .0455, -2.4, boxes[0].mark, lv)
        elif form == "B":
            boxes = column(hand, 0., 3, ((.002, .003, -1.2), (-.005, -.003, 2.3), (.005, -.002, -1.6)), load=.42,
                           box0=dict(splits=((0, .010),), dents=((0, .20, .07, .070, .006), (3, .12, .09, .08, .005)), corners=((-1, -1, .010, .055),)),
                           box1=dict(knocks=((-1, -1, .014, .066),), dents=((1, .10, .11, .06, .004),), yaw_lid=.8, labelled=True),
                           box2=dict(lift=.011, yaw_lid=-1.3, dents=((0, .09, .07, .045, .003),)))

            def extras(skin, lv, hand):
                over_lid(skin, boxes[2], -.045, .048, lv, hand, (.062, .046))
                sticker(skin, boxes[1].wall(0), .150, .084, .100, .0465, 1.6, boxes[1].mark, lv)
        else:
            boxes = column(hand, 0., 3, ((-.002, .002, .8), (.004, .004, -1.4), (.002, -.006, 2.6)), load=.28,
                           box0=dict(knocks=((-1, -1, .007, .040),), corners=((1, -1, .012, .060),)),
                           box1=dict(splits=((0, .009),), dents=((0, .10, .11, .055, .004),), yaw_lid=1.0),
                           box2=dict(splits=((0, .012), (2, .010)), knocks=((-1, 1, .010, .055),), yaw_lid=-.6))

            def extras(skin, lv, hand):
                over_lid(skin, boxes[2], .060, .048, lv, hand, (.050, .070))
                over_lid(skin, boxes[2], -.104, .048, lv, hand, (.044, .052), lengthwise=True)
                patch(skin, boxes[0], 3, .030, .046, lv, hand, (.045, .070))
        return boxes, extras
    return make


def stack5(form):
    # Three at Unity's -x, two beside them.
    def make(hand):
        if form == "A":
            boxes = column(hand, .1585, 3, ((0., .002, .6), (.003, -.005, -1.7), (-.003, .004, 1.2)),
                           box0=dict(dents=((0, .09, .06, .06, .004),), knocks=((1, -1, .010, .050),)), box1=dict(splits=((3, .011),), yaw_lid=.6), box2=dict(knocks=((1, -1, .012, .064),), yaw_lid=-.8))
            boxes += column(hand, -.1585, 2, ((-.001, -.003, -.9), (-.002, .005, 1.8)), first=3, box0=dict(knocks=((-1, -1, .009, .046),), labelled=True), box1=dict(splits=((0, .012),), dents=((0, .2, .08, .06, .004),), yaw_lid=.5))

            def extras(skin, lv, hand):
                patch(skin, boxes[1], 0, .027, .046, lv, hand, (.040, .050))
                over_lid(skin, boxes[4], .050, .048, lv, hand, (.040, .050))
                sticker(skin, boxes[3].wall(0), .150, .080, .098, .0455, 2.1, boxes[3].mark, lv)
        elif form == "B":
            boxes = column(hand, .1585, 3, ((.001, -.002, -1.0), (-.004, .004, 1.4), (.004, .002, -.8)), load=.40,
                           box0=dict(splits=((0, .006),), corners=((1, -1, .010, .05),)), box1=dict(knocks=((-1, -1, .008, .054),), dents=((0, .22, .1, .05, .004),)),
                           box2=dict(lift=.010, yaw_lid=.5))
            boxes += column(hand, -.1585, 2, ((-.002, .003, .7), (.001, -.004, -2.0)), first=3, box0=dict(dents=((0, .1, .07, .07, .005),)), box1=dict(knocks=((-1, -1, .013, .070), (1, 1, .008, .05)), yaw_lid=-.9))

            def extras(skin, lv, hand):
                sheet_out(skin, boxes[2], .016, lv, hand, .074, .026)
                sticker(skin, boxes[4].skirt(0), .110, .0285, .098, .0455, 1.2, boxes[4].mark, lv)
                over_lid(skin, boxes[2], -.070, .048, lv, hand, (.050, .040))
        else:
            boxes = column(hand, .1585, 3, ((-.001, .003, 1.1), (.004, .002, -.6), (-.002, -.005, 2.2)), load=.30,
                           box0=dict(knocks=((-1, -1, .008, .042),)), box1=dict(dents=((0, .15, .06, .08, .006),), yaw_lid=-.9), box2=dict(splits=((0, .009),), knocks=((-1, 1, .006, .05),)))
            boxes += column(hand, -.1585, 2, ((0., -.002, -.5), (.001, .003, .9)), first=3, load=.5, box0=dict(splits=((3, .007),)), box1=dict(yaw_lid=.7, lift=.008))

            def extras(skin, lv, hand):
                patch(skin, boxes[2], 0, .025, .046, lv, hand, (.070, .055), .004)
                over_lid(skin, boxes[4], .106, .048, lv, hand, (.045, .045), lengthwise=True)
                sticker(skin, boxes[0].skirt(0), .190, .029, .098, .0455, -1.5, boxes[0].mark, lv)
        return boxes, extras
    return make


def sagging(form):
    def make(hand):
        x = -.004
        if form == "A":
            boxes = column(hand, x, 4, ((0., 0., 0.), (-.005, -.002, -1.2), (-.005, -.001, .8), (-.004, -.002, -2.0)), load=.36,
                           box0=dict(corners=((-1, -1, .013, .060),), knocks=((1, -1, .012, .06),), lean=(-.004, 0.)), box1=dict(splits=((3, .012),), lean=(-.003, -.002), dents=((0, .2, .08, .07, .005),)),
                           box2=dict(knocks=((-1, -1, .013, .066),), dents=((0, .1, .1, .05, .004),)), box3=dict(splits=((0, .010),), yaw_lid=1.0))

            def extras(skin, lv, hand):
                patch(skin, boxes[1], 0, .024, .046, lv, hand, (.050, .060))
                over_lid(skin, boxes[3], .050, .048, lv, hand, (.050, .060))
        elif form == "B":
            boxes = column(hand, x - .004, 4, ((0., .002, .9), (.003, -.004, 1.1), (-.006, .003, -1.8), (-.003, -.003, 1.5)), load=.40,
                           box0=dict(splits=((0, .010),), lean=(.002, -.002), dents=((0, .08, .07, .06, .005),)), box1=dict(knocks=((1, -1, .014, .070),), lean=(-.004, 0.)),
                           box2=dict(corners=((1, -1, .011, .055),), splits=((3, .009),), labelled=True), box3=dict(lift=.009, yaw_lid=-1.2))

            def extras(skin, lv, hand):
                sticker(skin, boxes[2].wall(0), .155, .083, .100, .0465, -1.8, boxes[2].mark, lv)
        else:
            boxes = column(hand, x - .002, 4, ((.001, -.002, -.7), (-.004, .003, -1.3), (-.001, -.005, 1.9), (-.005, .002, -.9)), load=.34,
                           box0=dict(knocks=((-1, -1, .011, .055),), lean=(-.003, .001)), box1=dict(dents=((0, .14, .1, .08, .006),), splits=((0, .008),)),
                           box2=dict(knocks=((1, -1, .010, .052), (-1, 1, .01, .06))), box3=dict(splits=((3, .012),), knocks=((1, -1, .010, .050),)))

            def extras(skin, lv, hand):
                patch(skin, boxes[3], 0, .027, .046, lv, hand, (.045, .065))
                sticker(skin, boxes[1].skirt(0), .105, .0285, .098, .0455, 2.0, boxes[1].mark, lv)
                over_lid(skin, boxes[3], -.080, .048, lv, hand, (.040, .045))
        return boxes, extras
    return make


def single(form):
    def make(hand):
        place = Matrix.Identity(4)
        if form == "A":
            box = Carton(0, place, hand, bare=True, knocks=((1, -1, .009, .050),), yaw_lid=.6, dents=((0, .08, .07, .05, .003),))
            extras = lambda skin, lv, hand: sticker(skin, box.skirt(0), .120, .0285, .098, .0455, 1.4, box.mark, lv)
        elif form == "B":
            box = Carton(0, place, hand, bare=True, lift=.010, yaw_lid=-1.0, splits=((0, .006),))

            def extras(skin, lv, hand):
                sheet_out(skin, box, .232, lv, hand, .046, .013)
                over_lid(skin, box, .040, .048, lv, hand, (.045, .050))
        elif form == "C":
            box = Carton(0, place, hand, bare=True, splits=((3, .0065),), knocks=((1, 1, .007, .050),), yaw_lid=.1, corners=((1, -1, .008, .045),))

            def extras(skin, lv, hand):
                over_lid(skin, box, -.102, .048, lv, hand, (.055, .048), lengthwise=True)
                patch(skin, box, 3, .028, .046, lv, hand, (.045, .050))
        else:
            box = Carton(0, place, hand, bare=True, knocks=((-1, -1, .009, .056), (1, 1, .004, .040)), dents=((0, .21, .08, .07, .005), (1, .2, .1, .07, .005)), yaw_lid=-.25, labelled=True)
            extras = lambda skin, lv, hand: sticker(skin, box.wall(0), .152, .082, .100, .0465, -2.2, box.mark, lv)
        return [box], extras
    return make


def open_box(form):
    def make(hand):
        box = Carton(0, Matrix.Identity(4), hand, lid=False, bare=True, dents=((0, .09, .10, .05, .003),), corners=((1, -1, .007, .04),))

        def extras(skin, lv, hand):
            if form == "A": folders(skin, box, lv, hand, raised=9)
            else: folders(skin, box, lv, hand, first=-.150, last=.160, lean=(3., 9.), raised=4, loose=1.25)
            lid_beside(skin, box, Matrix.Translation((-(W / 2. + .045 + LW / 2.), -.030, 0.)) @ Matrix.Rotation(math.radians(-6. if form == "A" else -4.5), 4, "Z"), lv)
        return [box], extras
    return make


CUBE = .457                               # the plain one: 18 in every way


def mover(form):
    """A moving box: four flaps, the outer two meet over the middle, and a strip of tape holds them."""
    def make(hand):
        box = Carton(0, Matrix.Identity(4), hand, load=.35, lid=False, bare=True, size=(CUBE, CUBE, CUBE),
                     dents=((0, .31, .15, .11, .009), (1, .12, .25, .13, .010), (3, .30, .2, .12, .008)) if form == "A" else ((0, .12, .28, .12, .010), (3, .2, .12, .1, .007)),
                     corners=((1, -1, .016, .085),) if form == "A" else ((-1, -1, .012, .07), (1, 1, .014, .08)))
        box.squash = .012
        box.build = lambda skin, lv, rnd: None
        rise = (hand.uniform(.001, .0025), hand.uniform(.0025, .0042))
        half = CUBE / 2.

        def top(x, y):
            # Each flap has a bend of its own towards the seam.
            side = 0 if x < 0. else 1
            near = 1. - min(1., abs(x) / half)
            return box.body(x, y, CUBE) + Vector((0., 0., rise[side] * near ** 2 * (1. + .8 * noise.noise(Vector((side * 5., y * 7., box.seed)))) - .0020 * math.sin(math.pi * near)))

        def extras(skin, lv, hand):
            lines = (spread(CUBE, .0018, .0036, .014, .034, .070, .130), spread(CUBE, .0036, .070), [0., CUBE])[lv]
            rows = ([0., .010, .024, .050, .085, .150, .230, .310, .390, .440, CUBE], [0., .050, .150, .310, CUBE], [0., CUBE])[lv]
            for k in range(4):
                skin.sheet(box.wall(k), lines, rows, MOVER, box.mark + (8. if k > 1 else 0.), wear=lambda u, v, k=k: (box.foot_crease(*box.on(k, u), v) if lv < 2 else FAR, FAR))
            for side in (-1, 1):
                xs = sorted(side * x for x in ([.0018, .020, .050, .100, .160, half - .0036, half - .0011], [.0018, .070, half - .0011], [.0, half - .0011])[lv])
                ys = ([-half + .0011, -.16, -.08, 0., .08, .16, half - .0011], [-half + .0011, 0., half - .0011], [-half + .0011, half - .0011])[lv]
                skin.sheet(top, xs, ys, MOVER_TOP, box.mark, at=lambda x, y: (x + half, y + half))
            if lv < 2: skin.sheet(lambda x, y: box.body(x, y, CUBE) - Vector((0., 0., .008)), [-.012, .012], [-half + .004, half - .004], INSIDE, box.mark, at=lambda x, y: (x + half, y + half), wear=lambda u, v: (FAR, .05))
            n = (5, 2, 1)[lv]
            crown = lambda t, y: Vector(((top(min(-.002, t), y) + top(max(.002, t), y)) / 2.)[:2] + (max(top(-.012, y).z, top(.012, y).z) + .0006,)) if abs(t) < .012 else top(t, y) + Vector((0., 0., .0006))
            steps = [lambda t, z=CUBE - .075 + .073 * k / n: offset(box.wall(0), half + t, z, .0005) for k in range(n + 1)]
            steps += [lambda t, y=-half + .002 + (CUBE - .004) * k / ((10, 4, 1)[lv]): crown(t, y) for k in range((11, 5, 2)[lv])]
            steps += [lambda t, z=CUBE - .002 - .068 * k / n: offset(box.wall(2), half - t, z, .0005) for k in range(n + 1)]
            strip(skin, steps, .048, box.mark, lv, hand)
        return [box], extras
    return make


def bundle(form):
    """Flattened boxes on a heap, held by two straps that cut into them."""
    def make(hand):
        sheets = []
        for k in range(8):
            sheets.append((hand.uniform(-.0055, .0055), hand.uniform(-.0065, .0065), math.radians(hand.uniform(-.55, .55)), hand.uniform(.0, 9.), .595 - hand.uniform(0., .006), .892 - hand.uniform(0., .008)))
        thick, straps = .0092, (-.262, .255)

        def place(k, x, y, z):
            dx, dy, turn, seed, _, _ = sheets[k]
            pinch = sum(max(0., 1. - abs(y - s) / .07) for s in straps)
            lift = .0026 * noise.noise(Vector((x * 3.1, y * 2.7, seed))) * (k / 7.) - .0022 * (k + z / thick) / 8. * pinch * (1. if abs(x) > .2 else .6)
            return Vector((x * math.cos(turn) - y * math.sin(turn) + dx, x * math.sin(turn) + y * math.cos(turn) + dy, .0005 + k * .00965 + z + max(-.0016, lift)))

        def extras(skin, lv, hand):
            for k, (_, _, _, _, w, l) in enumerate(sheets):
                xs = [[-w / 2., -.20, -.07, .07, .20, w / 2.], [-w / 2., 0., w / 2.], [-w / 2., w / 2.]][lv]
                ys = [[-l / 2., -.36, -.262, -.16, 0., .15, .255, .36, l / 2.], [-l / 2., -.262, 0., .255, l / 2.], [-l / 2., l / 2.]][lv]
                skin.sheet(lambda x, y: place(k, x, y, thick), xs, ys, FLAT, k % 7 + (.5 if k == 7 else 0.), at=lambda x, y: (x + .3, y + .45))
                for side in range(4):
                    along = ys if side % 2 else xs
                    spot = (lambda u, v: place(k, u, -l / 2., v), lambda u, v: place(k, w / 2., u, v), lambda u, v: place(k, -u, l / 2., v), lambda u, v: place(k, -w / 2., -u, v))[side]
                    along = along if side < 2 else [-a for a in reversed(along)]
                    for layer in range(1 if lv == 2 else 2):
                        part = thick if lv == 2 else thick / 2.
                        skin.sheet(spot, along, [layer * part, (layer + 1) * part], EDGE, k % 7, at=lambda u, v: (u + .45, (v - layer * part) / part * .0033), wear=lambda u, v: (FAR, .75))
            for s in straps:
                # Taut: straight up past the widest sheet, and flat across the top one.
                left, right = (max(side * place(k, side * sheets[k][4] / 2., s, 0.).x for k in range(8)) + .0011 for side in (-1, 1))
                over = lambda t, x: place(7, x, s + t, thick) + Vector((0., 0., .0009))
                crown = max(over(0., -.29).z, over(0., .29).z)
                steps = [lambda t, z=z: Vector((-left, s + t, z)) for z in (.0015, crown - .004)]
                steps += [lambda t, x=x: over(t, x) for x in ((-.291, -.20, -.07, .07, .20, .291) if lv < 2 else (-.291, .291))]
                steps += [lambda t, z=z: Vector((right, s + t, z)) for z in (crown - .004, .0015)]
                strip(skin, steps, .013, 0., 2 if lv else 1, hand, (False, False), STRAP)
        return [], extras
    return make


_FORMS = {"Kit_RecordsCarton": (single, "ABCD"), "Kit_RecordsCarton_Plain": (mover, "AB"), "Kit_RecordsCarton_FlatBundle": (bundle, "A"), "Kit_RecordsCarton_LidOff": (open_box, "AB"), "Kit_RecordsCarton_Stack3": (stack3, "ABC"),
          "Kit_RecordsCarton_Stack5": (stack5, "ABC"), "Kit_RecordsCarton_Sagging": (sagging, "ABC")}
SLOTS = {}                               # and a builder for each name; gen_unreal_props.py lists them by Unity's script
for _kit, (_make, _forms) in _FORMS.items():
    for _form in _forms:
        _name = _kit if _form == "A" else f"{_kit}__{_form}"
        SLOTS[_name] = ((CARD,),) * 3
        globals()["build" + _name[3:]] = lambda kit, make=_make, form=_form, name=_name: assemble(kit, name, make(form))
