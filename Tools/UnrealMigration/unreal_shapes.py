"""Shapes that moulded and folded things are made of, for the Unreal build only: outlines with round corners, skins over them, flat faces
with openings that have a rim and a depth, cables that bend. Everything that touches is one mesh, so unreal_wear.py knows its edges.

Blender axes. A plane is a function of (right, up, out) as one looks at it: FRONT for -y, TOP for +z, LEFT for -x and so on.
"""
import json
import math
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector

import kitlib
from unreal_wear import REACH


def front(y, x=0., z=0.): return lambda u, v, w=0.: Vector((x + u, y - w, z + v))
def back(y, x=0., z=0.): return lambda u, v, w=0.: Vector((x - u, y + w, z + v))
def top(z, x=0., y=0.): return lambda u, v, w=0.: Vector((x + u, y + v, z + w))
def right(x, y=0., z=0.): return lambda u, v, w=0.: Vector((x + w, y + u, z + v))
def left(x, y=0., z=0.): return lambda u, v, w=0.: Vector((x - w, y - u, z + v))


def rounded(width, height, radius, steps, centre=(0., 0.)):
    """A rectangle with round corners, against the clock, starting at the right side's lower end."""
    hw, hh = width / 2., height / 2.
    radius = max(1e-5, min(radius, hw - 1e-5, hh - 1e-5))
    out = []
    for quarter, (sx, sy) in enumerate(((1, -1), (1, 1), (-1, 1), (-1, -1))):
        for k in range(steps + 1):
            a = math.radians(-90. + 90. * quarter + 90. * k / steps)
            out.append((centre[0] + sx * (hw - radius) + radius * math.cos(a), centre[1] + sy * (hh - radius) + radius * math.sin(a)))
    return out


def circle(radius, sides, centre=(0., 0.)):
    return [(centre[0] + radius * math.cos(2. * math.pi * k / sides), centre[1] + radius * math.sin(2. * math.pi * k / sides)) for k in range(sides)]


def apart(a, b):
    """The least distance between two closed lines."""
    def way(points, line):
        best = 1.
        for p in points:
            for q, r in zip(line, line[1:] + line[:1]):
                dx, dy = r[0] - q[0], r[1] - q[1]
                t = max(0., min(1., ((p[0] - q[0]) * dx + (p[1] - q[1]) * dy) / max(dx * dx + dy * dy, 1e-12)))
                best = min(best, math.hypot(p[0] - q[0] - t * dx, p[1] - q[1] - t * dy))
        return best
    return min(way(a, b), way(b, a))


def thin(points):
    """How narrow an outline is."""
    us, vs = [p[0] for p in points], [p[1] for p in points]
    return min(max(us) - min(us), max(vs) - min(vs))


class Body:
    """One piece of plastic, steel or paper."""

    def __init__(self):
        self.mesh = bmesh.new()

    def rings(self, rings, inward=False, close=False):
        """A skin from ring to ring, the first nearest to the eye, all against the clock. inward: the walls of an opening."""
        rows = [[self.mesh.verts.new(p) for p in ring] for ring in rings]
        for a, b in zip(rows, rows[1:]):
            for i in range(len(a)):
                j = (i + 1) % len(a)
                quad = (a[i], b[i], b[j], a[j])
                self.mesh.faces.new(quad[::-1] if inward else quad)
        if close: self.mesh.faces.new(rows[-1] if inward else rows[-1][::-1])
        return self

    def fill(self, outline, holes, plane, out=0.):
        """A flat face with openings. Outlines are lists of points, or functions of how far to go into the face: then the face gets the
        frame along every edge that unreal_wear.py needs, as wide as its neighbours allow."""
        if callable(outline):
            loops = [outline] + list(holes)
            at = [loop(0.) for loop in loops]
            wide = [min([REACH] + [.44 * apart(at[i], at[k]) for k in range(len(at)) if k != i]) for i in range(len(at))]
            wide[0] = min(wide[0], .36 * thin(at[0]))
            ring, near = self.mesh.faces.layers.int.get("fr_ring") or self.mesh.faces.layers.int.new("fr_ring"), self.mesh.verts.layers.float.get("fr_near") or self.mesh.verts.layers.float.new("fr_near")
            ahead = plane(0., 0., 1.) - plane(0., 0., 0.)
            for loop, t in zip(loops, wide):
                outer, inner = ([self.mesh.verts.new(plane(u, v, out)) for u, v in loop(d)] for d in (0., t))
                for v in inner: v[near] = 1.
                for i in range(len(outer)):
                    j = (i + 1) % len(outer)
                    if (outer[i].co - outer[j].co).length < 3e-5: continue
                    face = self.mesh.faces.new((outer[i], outer[j], inner[j], inner[i]))
                    face[ring] = 1
                    face.normal_update()
                    if face.normal.dot(ahead) < 0.: face.normal_flip()
            made = self.fill(loops[0](wide[0]), [loop(t) for loop, t in zip(loops[1:], wide[1:])], plane, out).last
            for face in made: face[ring] = 2
            return self
        curve = bpy.data.curves.new("outline", "CURVE")
        curve.dimensions, curve.fill_mode = "2D", "BOTH"
        for points in [outline] + list(holes):
            line = curve.splines.new("POLY")
            line.points.add(len(points) - 1)
            for point, (u, v) in zip(line.points, points): point.co = (u, v, 0., 1.)
            line.use_cyclic_u = True
        holder = bpy.data.objects.new("outline", curve)
        bpy.context.scene.collection.objects.link(holder)
        bpy.context.view_layer.update()
        flat = bpy.data.meshes.new_from_object(holder.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        bpy.data.objects.remove(holder)
        verts = [self.mesh.verts.new(plane(v.co.x, v.co.y, out)) for v in flat.vertices]
        ahead, self.last = (plane(0., 0., 1.) - plane(0., 0., 0.)).normalized(), []
        for polygon in flat.polygons:
            face = self.mesh.faces.new([verts[k] for k in polygon.vertices])
            face.normal_update()
            if face.normal.dot(ahead) < 0.: face.normal_flip()
            self.last.append(face)
        bpy.data.meshes.remove(flat)
        return self

    def made(self, kit, name, slot, lods="0", kind=None, number=None, wear=True):
        bmesh.ops.remove_doubles(self.mesh, verts=self.mesh.verts[:], dist=3e-5)
        bmesh.ops.dissolve_degenerate(self.mesh, edges=self.mesh.edges[:], dist=1e-6)
        obj = kit._new_object(name, self.mesh, slot, "metres", "xz")
        return tell(obj, lods, kind, number, wear)


def tell(obj, lods="0", kind=None, number=None, wear=True):
    obj["fr_lods"] = lods
    if kind is not None: obj["fr_kind"] = kind
    if number is not None: obj["fr_number"] = number
    if not wear: obj["fr_wear"] = False
    return obj


def bevel(plane, outline_at, edge, steps, out=0.):
    """The rings of a round edge: outline_at(inset) gives the outline, edge metres is the radius; from the face to the wall."""
    return [[plane(u, v, out - edge * (1. - math.cos(a))) for u, v in outline_at(edge * (1. - math.sin(a)))] for a in (math.pi / 2. * k / steps for k in range(steps + 1))]


def block(kit, name, slot, plane, size, radius=.002, edge=.0008, lv=0, lods="0", at=(0., 0.), out=0., depth=None, kind=None, number=None, dish=0.):
    """A moulded block that stands out of a plane by size[2] (and goes depth below it)."""
    w, h, t = size
    steps, round_ = ((3, 4), (1, 2), (1, 1))[lv]
    outline = lambda inset: rounded(w - 2. * inset, h - 2. * inset, max(radius - inset, 2e-5), round_, at)
    body = Body()
    shell = bevel(plane, outline, edge, steps, out + t)
    shell.append([plane(u, v, out - (depth or 0.)) for u, v in outline(0.)])
    body.rings(shell)
    if dish:
        # The middle lies a little lower, as on everything a finger pushes.
        rings = [shell[0]]
        for k in (1, 2, 3): rings.append([plane(at[0] + (u - at[0]) * (1. - k / 3.2), at[1] + (v - at[1]) * (1. - k / 3.2), out + t - dish * math.sin(math.pi / 2. * k / 3.)) for u, v in outline(edge)])
        body.rings(rings, inward=True, close=True)
    else: body.fill(lambda d: outline(edge + d), [], plane, out + t)
    return body.made(kit, name, slot, lods, kind, number)


def opening(kit, name, body, plane, outline_at, depth, lv, edge=.0006, floor=None, lods="0", out=0., wall=None, kind=None):
    """What an opening in a face needs: a round rim (joined to the face's body), walls and a floor. Returns its outline for the face's fill."""
    steps = (2, 1, 1)[lv]
    rim = [[plane(u, v, out - edge * (1. - math.cos(a))) for u, v in outline_at(edge * (1. - math.sin(a)))] for a in (math.pi / 2. * k / steps for k in range(steps + 1))]
    (body if wall is None else body).rings(rim + [[plane(u, v, out - depth) for u, v in outline_at(0.)]], inward=True)
    if floor:
        ground = Body().fill(outline_at(0.), [], plane, out - depth)
        ground.made(kit, name, floor, lods, kind, wear=False)
    return lambda d: outline_at(edge + d)


def hole(width, height, radius, steps, at=(0., 0.)):
    """An opening's outline, larger by what its rim takes."""
    return lambda more: rounded(width + 2. * more, height + 2. * more, radius + more, steps, at)


def curve(points, steps):
    """A smooth line through points (Catmull-Rom)."""
    p = [Vector(q) for q in points]
    p = [2. * p[0] - p[1]] + p + [2. * p[-1] - p[-2]]
    out = []
    for a, b, c, d in zip(p, p[1:], p[2:], p[3:]):
        for k in range(steps):
            t = k / steps
            out.append(.5 * (2. * b + (c - a) * t + (2. * a - 5. * b + 4. * c - d) * t * t + (3. * b - a - 3. * c + d) * t ** 3))
    return out + [p[-2]]


def cable(kit, name, slot, points, radius, sides, lods="0", kind=None):
    """A round cable along points."""
    points = [Vector(p) for p in points]
    mesh, rows, side = bmesh.new(), [], None
    for i, p in enumerate(points):
        ahead = (points[min(i + 1, len(points) - 1)] - points[max(i - 1, 0)]).normalized()
        if side is None: side = ahead.orthogonal().normalized()
        side = (side - ahead * side.dot(ahead)).normalized()
        up = ahead.cross(side)
        r = radius(i / (len(points) - 1)) if callable(radius) else radius
        rows.append([mesh.verts.new(p + r * (math.cos(a) * side + math.sin(a) * up)) for a in (2. * math.pi * k / sides for k in range(sides))])
    for a, b in zip(rows, rows[1:]):
        for i in range(sides):
            j = (i + 1) % sides
            mesh.faces.new((a[i], a[j], b[j], b[i]))
    mesh.faces.new(rows[0][::-1])
    mesh.faces.new(rows[-1])
    return tell(kit._new_object(name, mesh, slot, "metres", "xz"), lods, kind, wear=False)


def letters(kit, name, text, size, plane, slot, lods="0", font="RobotoCondensed/RobotoCondensed-Bold.ttf", at=(0., 0.), out=.00015, spacing=1., align="CENTER", resolution=2):
    """Printed letters: a thin skin on a plane."""
    line = bpy.data.curves.new(name, "FONT")
    line.body, line.size, line.align_x, line.align_y = text, size, align, "CENTER"
    line.space_character, line.resolution_u = spacing, resolution
    line.font = bpy.data.fonts.load(str(library() / "Assets/Fonts/Period1990" / font), check_existing=True)
    holder = bpy.data.objects.new(name, line)
    bpy.context.scene.collection.objects.link(holder)
    bpy.context.view_layer.update()
    flat = bpy.data.meshes.new_from_object(holder.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bpy.data.objects.remove(holder)
    mesh = bmesh.new()
    verts = [mesh.verts.new(plane(at[0] + v.co.x, at[1] + v.co.y, out)) for v in flat.vertices]
    ahead = plane(0., 0., 1.) - plane(0., 0., 0.)
    for polygon in flat.polygons:
        face = mesh.faces.new([verts[k] for k in polygon.vertices])
        face.normal_update()
        if face.normal.dot(ahead) < 0.: face.normal_flip()
    bpy.data.meshes.remove(flat)
    bmesh.ops.triangulate(mesh, faces=mesh.faces)
    return tell(kit._new_object(name, mesh, slot, "metres", "xz"), lods, wear=False)


def library():
    return Path(kitlib.__file__).resolve().parents[3]


def dress(kit, base):
    """Collision, stands, anchors, tags, distances and how it may lie in a heap, as Unity's model has them."""
    data = json.loads((library() / "Assets/Resources/Props/Models" / (base + ".json")).read_text(encoding="utf-8"))
    turn = lambda p: (-p[0], -p[2], p[1])
    for box in data["colliders"]: kit.collider(turn(box["centre"]), (box["size"][0], box["size"][2], box["size"][1]))
    if not data["colliders"]: kit.no_collider()
    for stand in data["supports"]: kit.support(stand["name"], turn(stand["centre"]), tuple(stand["size"]))
    for anchor in data["anchors"]: kit.anchor(anchor["name"], turn(anchor["pos"]))
    kit.tag(*data["tags"])
    for key in ("pile", "lodDistances", "lodBudget", "lodRatios", "service"):
        if key in data: kit.meta[key] = data[key]
    return data


def fits(kit, data, slack=.004):
    """Stops when a model reaches outside Unity's bounds by more than slack."""
    bpy.context.view_layer.update()
    points = [part.matrix_world @ v.co for part in kit.parts for v in part.data.vertices]
    low, high = data["boundsMin"], data["boundsMax"]
    for axis, (least, most) in enumerate(((-high[0], -low[0]), (-high[2], -low[2]), (low[1], high[1]))):
        at = [p[axis] for p in points]
        if min(at) < least - slack or max(at) > most + slack:
            raise SystemExit(f"{kit.name} reaches from {min(at):.4f} to {max(at):.4f} on axis {axis}, Unity's from {least:.4f} to {most:.4f}")
