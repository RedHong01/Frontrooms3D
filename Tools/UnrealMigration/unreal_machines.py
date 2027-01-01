"""What the machines and appliances share, for the Unreal build only (unreal_machines_*.py): prints, mouldings that run round an opening,
screws, louvres, feet and springs. Blender axes, -y is the front.
"""
import math

import bmesh
from mathutils import Matrix, Vector

import kitlib
import unreal_shapes as s
from unreal_shapes import Body, block, circle, hole, rounded, tell

for _slot, _look in {"Prop_Aluminium": ((.62, .62, .60), .4, 1.), "Prop_Chrome": ((.75, .75, .75), .15, 1.), "Prop_Rubber": ((.02, .02, .02), .8), "Prop_VendingFront": ((.4, .3, .2), .4),
                     "Prop_StainlessSatin": ((.5, .5, .5), .35, 1.)}.items(): kitlib.register_slot(_slot, *_look)


class Print:
    """Faces that carry a piece of a picture. at(cell, u, v) comes from unreal_machines_prints.py or is a plain rectangle's."""

    def __init__(self, at):
        self.mesh, self.at = bmesh.new(), at
        self.uv = self.mesh.loops.layers.uv.new("UVMap")

    def grid(self, cell, point, nu=1, nv=1, span=(0., 0., 1., 1.), both=False):
        """point(u, v) -> place, u to the right and v up, as one looks at it."""
        rows = [[(self.mesh.verts.new(point(i / nu, j / nv)), self.at(cell, span[0] + (span[2] - span[0]) * i / nu, span[1] + (span[3] - span[1]) * j / nv)) for i in range(nu + 1)] for j in range(nv + 1)]
        for a, b in zip(rows, rows[1:]):
            for i in range(nu):
                quad = [a[i], a[i + 1], b[i + 1], b[i]]
                self.face(quad)
                if both: self.face([(self.mesh.verts.new(p.co), t) for p, t in quad[::-1]])
        return self

    def face(self, quad):
        if len({tuple(round(c, 6) for c in p.co) for p, _ in quad}) < 3: return
        face = self.mesh.faces.new([p for p, _ in quad])
        for loop, (_, t) in zip(face.loops, quad): loop[self.uv].uv = t

    def flat(self, cell, plane, size, at=(0., 0.), out=.0002, turn=0., span=(0., 0., 1., 1.)):
        c, r = math.cos(math.radians(turn)), math.sin(math.radians(turn))

        def point(u, v):
            a, b = size[0] * (u - .5), size[1] * (v - .5)
            return plane(at[0] + a * c - b * r, at[1] + a * r + b * c, out)
        return self.grid(cell, point, span=span)

    def made(self, kit, name, slot, lods="0", kind=None, number=None):
        bmesh.ops.remove_doubles(self.mesh, verts=self.mesh.verts[:], dist=1e-6)
        return tell(kit._new_object(name, self.mesh, slot, "keep", "xz"), lods, kind, number)


def moulding(kit, name, slot, plane, outline, profile, lods="0", wear=True, kind=None):
    """A strip that runs round an opening: outline(more) is a closed line, profile a list of (more, out), from outside to inside."""
    return Body().rings([[plane(u, v, out) for u, v in outline(more)] for more, out in profile], inward=True).made(kit, name, slot, lods, kind, wear=wear)


def screw(kit, plane, at, radius=.0042, lods="0", slot="Prop_Chrome", turn=.4, high=.0016, hexagon=False):
    """The head of a screw, with its cross, or a washer-faced hexagon."""
    sides = 6 if hexagon else 12
    ring = lambda r, z: [plane(u, v, z) for u, v in circle(r, sides, at)]
    Body().rings([ring(radius * .62, high), ring(radius * .92, high * .55), ring(radius, 0.)]).fill(circle(radius * .62, sides, at), [], plane, high).made(kit, "screw", slot, lods, wear=False)
    if not hexagon:
        for k in (0, 1):
            a = turn + k * math.pi / 2.
            line = [(at[0] + x * math.cos(a) - y * math.sin(a), at[1] + x * math.sin(a) + y * math.cos(a)) for x, y in ((-radius * .5, -radius * .09), (radius * .5, -radius * .09), (radius * .5, radius * .09), (-radius * .5, radius * .09))]
            Body().fill(line, [], plane, high + .00015).made(kit, "screw cross", "Prop_Rubber", lods, wear=False)


def louvres(kit, name, slot, plane, width, pitch, count, lods="0", at=(0., 0.), lift=.0055, kind=None, dark=None):
    """Slits pushed out of a sheet: each a low roof, open below."""
    body, hollow = Body(), Body()
    for k in range(count):
        v = at[1] + pitch * ((count - 1) / 2. - k)
        w, h = width / 2., pitch * .62
        r = min(h, .006)
        top = [body.mesh.verts.new(plane(at[0] + u, v + h / 2., 0.)) for u in (-w, w)]
        low = [body.mesh.verts.new(plane(at[0] + u, v - h / 2., lift)) for u in (-w + r, w - r)]
        end = [body.mesh.verts.new(plane(at[0] + u, v - h / 2., 0.)) for u in (-w, w)]
        body.mesh.faces.new((low[0], low[1], top[1], top[0]))
        body.mesh.faces.new((end[0], low[0], top[0]))
        body.mesh.faces.new((low[1], end[1], top[1]))
        if dark:
            at_ = [hollow.mesh.verts.new(plane(at[0] + u, v + o, t)) for u, o, t in ((-w, -h / 2., .0003), (w, -h / 2., .0003), (w - r, -h / 2. + .0004, lift - .0006), (-w + r, -h / 2. + .0004, lift - .0006))]
            hollow.mesh.faces.new(at_)
    body.made(kit, name, slot, lods, kind, wear=False)
    if dark: hollow.made(kit, name + " dark", dark, lods, wear=False)
    else: hollow.mesh.free()


def foot(kit, x, y, height, lods="0", lv=0, radius=.021):
    """A levelling foot: a threaded rod, a nut, a pad."""
    sides = (16, 8)[lv]
    ring = lambda r, z: [Vector((x + u, y + v, z)) for u, v in circle(r, sides)]
    Body().rings([ring(.008, .012), ring(radius * .8, .011), ring(radius, .006), ring(radius, .0004)], close=True).made(kit, "foot pad", "Prop_Rubber", lods, wear=False)
    if lv == 0:
        ring6 = lambda r, z: [Vector((x + u, y + v, z)) for u, v in circle(r, 6)]
        Body().rings([ring6(.0120, .020), ring6(.0125, .019), ring6(.0125, .013), ring6(.0120, .012)], close=True).fill(circle(.012, 6, (x, y)), [], s.top(.020)).made(kit, "foot nut", "Prop_Chrome", lods, wear=False)
    Body().rings([ring(.0055, height), ring(.0055, .010)]).made(kit, "foot rod", "Prop_Chrome", lods, wear=False)


def spring(print_, cell, axis, radius, pitch, turns, per_turn, sides, wire, start=-90., hand=1, reach=None):
    """A wire spiral. axis(t, u, v): a point t metres along, u and v across. The picture gives its light: along it, and from above to below."""
    steps = int(turns * per_turn)
    long = reach or turns * pitch
    rows = []
    for k in range(steps + 1):
        t = k / per_turn
        a = math.radians(start) + hand * 2. * math.pi * t
        c, r = math.cos(a), math.sin(a)
        rows.append([(print_.mesh.verts.new(axis(t * pitch + wire * math.sin(b) * 1., (radius + wire * math.cos(b)) * c, (radius + wire * math.cos(b)) * r)),
                      print_.at(cell, min(1., t * pitch / long), .5 + .48 * (r * .8 + .2 * math.cos(b) * r))) for b in (2. * math.pi * m / sides for m in range(sides))])
    for a, b in zip(rows, rows[1:]):
        for i in range(sides):
            j = (i + 1) % sides
            print_.face([a[i], a[j], b[j], b[i]][::-hand])
    return print_


def stands(kit, but=()):
    """What stands on the floor knows it: shoes, mops and hands reach it."""
    for part in kit.parts:
        if part.name.split(".")[0] not in but: part["fr_stands"] = True


def cap(kit, print_, cell, slot, plane, size, at, high, lods="0", slope=.0012, kind=None, number=None):
    """A small key: four walls that lean in, and the print on its top."""
    w, h = size
    low, upper = rounded(w, h, .0008, 1, at), rounded(w - 2. * slope, h - 2. * slope, .0008, 1, at)
    Body().rings([[plane(u, v, high) for u, v in upper], [plane(u, v, 0.) for u, v in low]]).fill(upper, [], plane, high).made(kit, "key", slot, lods, kind, number, wear=False)
    if print_: print_.flat(cell, plane, (w - 2. * slope, h - 2. * slope), at, high + .0001)
