"""Covers, ribbed fronts, casters and bars for the copier and the water cooler (unreal_machines_copier.py, unreal_machines_cooler.py), for the
Unreal build only. An outline here is a function of how far to go inside, as unreal_shapes.py wants it, and may have any straight sides.
"""
import math

import bmesh
from mathutils import Vector

import unreal_shapes as s
from unreal_shapes import Body, circle, opening, rounded


def shape(points, radii, steps):
    """An outline with straight sides and round corners, against the clock. radii: one for all corners, or one each. Corners that point
    inwards keep their round as well, so that a cover can have shoulders."""
    corners = [Vector(p) for p in points]
    count = len(corners)
    radii = list(radii) if isinstance(radii, (list, tuple)) else [radii] * count

    def at(inset):
        moved, turns = [], []
        for i, p in enumerate(corners):
            before, after = (p - corners[i - 1]).normalized(), (corners[(i + 1) % count] - p).normalized()
            n1, n2 = Vector((-before.y, before.x)), Vector((-after.y, after.x))
            cross = before.x * after.y - before.y * after.x
            far = (n2 - n1) * inset
            along = (far.x * after.y - far.y * after.x) / cross if abs(cross) > 1e-6 else 0.
            moved.append(p + n1 * inset + before * along)
            turns.append(cross)
        out = []
        for i, p in enumerate(moved):
            r = max(radii[i] - inset, 2e-5) if turns[i] >= 0. else max(radii[i] + inset, 2e-5)
            a, b = moved[i - 1] - p, moved[(i + 1) % count] - p
            room = .49 * min(a.length, b.length)
            a, b = a.normalized(), b.normalized()
            half = math.acos(max(-1., min(1., a.dot(b)))) / 2.
            if half > 1.5700:
                out += [(p.x, p.y)] * (steps + 1)
                continue
            t = min(r / math.tan(half), room)
            r = t * math.tan(half)
            centre = p + (a + b).normalized() * (r / math.sin(half))
            first, last = p + a * t - centre, p + b * t - centre
            start, sweep = math.atan2(first.y, first.x), 0.
            sweep = (math.atan2(last.y, last.x) - start + math.pi) % (2. * math.pi) - math.pi
            for k in range(steps + 1):
                q = start + sweep * k / steps
                out.append((centre.x + r * math.cos(q), centre.y + r * math.sin(q)))
        return out
    return at


def box(width, height, radius, steps, at=(0., 0.)):
    """A rectangle as such an outline."""
    return lambda inset: rounded(width - 2. * inset, height - 2. * inset, max(radius - inset, 2e-5), steps, at)


def panel(kit, name, slot, plane, outline, thick, edge=.0012, lv=0, lods="0", out=0., depth=0., holes=(), groove=None, kind=None, number=None, steps=None, wear=True):
    """A moulded cover: a round edge, a wall, a face with openings. holes: (outline as unreal_shapes.hole gives it, depth, floor's finish
    or None, rim). groove: (outline of its outer side as a function of more, width, depth): a line pressed into the face."""
    steps = steps or (3, 1)[min(lv, 1)]
    body = Body()
    body.rings(s.bevel(plane, outline, edge, steps, out + thick) + [[plane(u, v, out - depth) for u, v in outline(0.)]])
    wells = [opening(kit, name + " well", body, plane, where, deep, lv, rim, floor, lods, out=out + thick) for where, deep, floor, rim in holes]
    if groove and lv == 0:
        line, wide, deep = groove
        body.rings([[plane(u, v, out + thick - d) for u, v in line(-m)] for m, d in ((0., 0.), (wide * .3, deep), (wide * .7, deep), (wide, 0.))], inward=True)
        body.fill(lambda d: outline(edge + d), wells + [lambda d: line(d)], plane, out + thick)
        body.fill(lambda d: line(-wide - d), [], plane, out + thick)
    else: body.fill(lambda d: outline(edge + d), wells, plane, out + thick)
    return body.made(kit, name, slot, lods, kind, number, wear)


def bar(kit, name, slot, outline, x0, x1, edge, lv=0, lods="0", right=(), left=(), kind=None, number=None):
    """A piece with one section from x0 to x1; outline is in (y, z), against the clock as seen from the right. right and left: openings in its
    ends, as in panel, in (y, z) and in (-y, z)."""
    steps = (3, 1)[min(lv, 1)]
    body = Body()
    at = lambda u, v, x: Vector((x, u, v))
    turn = [math.pi / 2. * k / steps for k in range(steps + 1)]
    rows = [[at(u, v, x1 - edge * (1. - math.cos(a))) for u, v in outline(edge * (1. - math.sin(a)))] for a in turn]
    rows += [[at(u, v, x0 + edge * (1. - math.cos(a))) for u, v in outline(edge * (1. - math.sin(a)))] for a in turn[::-1]]
    body.rings(rows)
    for plane, mirror, holes in ((s.right(x1), 1., right), (s.left(x0), -1., left)):
        wells = [opening(kit, name + " well", body, plane, where, deep, lv, rim, floor, lods) for where, deep, floor, rim in holes]
        face = (lambda d, m=mirror: [(m * u, v) for u, v in outline(edge + d)][::1 if m > 0. else -1])
        body.fill(face, wells, plane)
    return body.made(kit, name, slot, lods, kind, number)


def ribs(body, plane, x0, x1, v0, v1, pitch, deep, wide, out=0., start=0., simple=False, closed=lambda side, v: True):
    """A field of fine grooves that run across, from x0 to x1. They lie at start + k * pitch, so that fields side by side match; closed tells
    at which side (0 or 1) a groove at height v ends. The flat land between them is told not to wear; the grooves collect dirt by themselves (unreal_wear.frame)."""
    mesh = body.mesh
    ring = mesh.faces.layers.int.get("fr_ring") or mesh.faces.layers.int.new("fr_ring")
    mesh.verts.layers.float.get("fr_near") or mesh.verts.layers.float.new("fr_near")
    first = math.ceil((v0 + wide / 2. - start) / pitch)
    at, line = first, [(v0, 0., True)]
    while start + at * pitch + wide / 2. < v1:
        c = start + at * pitch
        line += [(c - wide / 2., 0., False), (c, -deep, False), (c + wide / 2., 0., True)] if simple else [(c - wide / 2., 0., False), (c - wide * .22, -deep, False), (c + wide * .22, -deep, False), (c + wide / 2., 0., True)]
        at += 1
    line.append((v1, 0., False))
    rows = [[mesh.verts.new(plane(x, v, out + d)) for x in (x0, x1)] for v, d, _ in line]
    for (a, b), (_, _, land) in zip(zip(rows, rows[1:]), line):
        face = mesh.faces.new((a[0], a[1], b[1], b[0]))
        if land: face[ring] = 2
    # The ends of the grooves.
    size = 3 if simple else 4
    k = 1
    while k + size - 1 < len(line):
        for side, way in ((0, 1), (1, -1)):
            if not closed(side, (line[k][0] + line[k + size - 1][0]) / 2.): continue
            face = mesh.faces.new([rows[j][side] for j in range(k, k + size)][::way])
            face[ring] = 2
        k += size
    return body


def cut(body, axis, at, plane, holes):
    """Opens a flat wall of a skin: the largest face at this place on an axis goes, and comes back with openings. plane looks at it."""
    wall = max((f for f in body.mesh.faces if abs(f.calc_center_median()[axis] - at) < 1e-4 and abs(f.normal[axis]) > .99), key=lambda f: f.calc_area())
    zero, across, up = plane(0., 0.), plane(1., 0.) - plane(0., 0.), plane(0., 1.) - plane(0., 0.)
    flat = [((v.co - zero).dot(across), (v.co - zero).dot(up)) for v in wall.verts]
    bmesh.ops.delete(body.mesh, geom=[wall], context="FACES_ONLY")
    u0, u1, v0, v1 = min(p[0] for p in flat), max(p[0] for p in flat), min(p[1] for p in flat), max(p[1] for p in flat)
    return body.fill([(u1, v0), (u1, v1), (u0, v1), (u0, v0)], holes, plane)


def wedge(line, x0, x1, e0, e1, lv):
    """A skin with one section from x0 to x1, each end with a round edge of its own; line is in (y, z), against the clock as seen from the right.
    Its faces can be opened (cut, open_up) before it is made."""
    steps, body, rows = (3, 1)[min(lv, 1)], Body(), []
    for x, edge, way, order in ((x1, e1, -1., 1), (x0, e0, 1., -1)):
        turns = [math.pi / 2. * k / steps for k in range(steps + 1)][::order]
        rows += [[Vector((x + way * edge * (1. - math.cos(a)), y, z)) for y, z in line(edge * (1. - math.sin(a)))] for a in turns]
    body.rings(rows)
    for x, edge, way in ((x1, e1, 1), (x0, e0, -1)): body.fill(lambda d, e=edge, m=way: [(m * y, z) for y, z in line(e + d)][::m], [], s.right(x) if way > 0 else s.left(x))
    return body


def open_up(body, plane, holes):
    """Like cut, for a face that leans: the largest face in the plane goes, and comes back with openings and the frame its edges need."""
    body.mesh.normal_update()
    zero = plane(0., 0.)
    across, up = plane(1., 0.) - zero, plane(0., 1.) - zero
    ahead = across.cross(up).normalized()
    wall = max((f for f in body.mesh.faces if f.normal.dot(ahead) > .9999 and abs((f.calc_center_median() - zero).dot(ahead)) < 1e-4), key=lambda f: f.calc_area())
    flat = [((v.co - zero).dot(across), (v.co - zero).dot(up)) for v in wall.verts]
    bmesh.ops.delete(body.mesh, geom=[wall], context="FACES_ONLY")
    u0, u1, v0, v1 = min(p[0] for p in flat), max(p[0] for p in flat), min(p[1] for p in flat), max(p[1] for p in flat)
    return body.fill(lambda d: [(u1 - d, v0 + d), (u1 - d, v1 - d), (u0 + d, v1 - d), (u0 + d, v0 + d)], holes, plane)


def caster(kit, x, y, top, lods="0", lv=0, radius=.0265, turn=20.):
    """A twin-wheel furniture caster under a stem: hood, two wheels, the axle between them."""
    c, r = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    place = lambda u, v, z: Vector((x + u * c - v * r, y + u * r + v * c, z))
    sides, off = (20, 10)[min(lv, 1)], .010
    for way in (-1., 1.):
        outer, inner = way * .0170, way * .0045
        ring = lambda q, u: [place(u, off + q * math.cos(a), radius + q * math.sin(a)) for a in (2. * math.pi * k / sides for k in range(sides))][::int(way)]
        rows = [ring(radius * .52, outer), ring(radius * .80, outer), ring(radius * .96, outer - way * .0012), ring(radius, outer - way * .0034), ring(radius, inner + way * .0020), ring(radius * .94, inner)] if lv == 0 else [ring(radius * .94, outer), ring(radius, outer - way * .002), ring(radius, inner)]
        wheel = Body().rings(rows, close=True)
        wheel.mesh.faces.new([wheel.mesh.verts.new(p) for p in rows[0]])
        wheel.made(kit, "caster wheel", "Prop_Rubber", lods, wear=False)
    # The hood covers the upper half of both wheels.
    arc = [math.radians(a) for a in ((-12., 20., 55., 90., 125., 160., 192.) if lv == 0 else (-10., 60., 120., 190.))]
    hood = Body()
    rows = [[place(u, off + (radius + grow) * math.cos(a), radius + (radius + grow) * math.sin(a)) for a in arc] for u, grow in ((-.0185, .0015), (-.0165, .0040), (.0165, .0040), (.0185, .0015))]
    made = [[hood.mesh.verts.new(p) for p in row] for row in rows]
    for a, b in zip(made, made[1:]):
        for i in range(len(arc) - 1): hood.mesh.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
    for row, way in ((made[0], -1), (made[-1], 1)): hood.mesh.faces.new([hood.mesh.verts.new(v.co) for v in row][::way])
    hood.made(kit, "caster hood", "Prop_PlasticGrey_Worn", lods, wear=False)
    ring = lambda q, z: [Vector((x + u, y + v, z)) for u, v in circle(q, (12, 8)[min(lv, 1)])]
    Body().rings([ring(.0085, top), ring(.0085, radius * 2. + .003)]).made(kit, "caster stem", "Prop_Chrome", lods, wear=False)


def adjuster(kit, x, y, top, lods="0", lv=0, radius=.0190):
    """A foot against tipping: a rubber pad, a flat nut and a short dull bolt."""
    ring = lambda r, z, sides=(16, 8)[min(lv, 1)]: [Vector((x + u, y + v, z)) for u, v in circle(r, sides)]
    Body().rings([ring(.0070, .0130), ring(radius * .72, .0120), ring(radius, .0075), ring(radius, .0004)], close=True).made(kit, "foot pad", "Prop_Rubber", lods, wear=False)
    Body().rings([ring(.0060, top), ring(.0060, .0100)]).made(kit, "foot bolt", "Prop_StainlessSatin", lods, wear=False)
    if lv == 0: Body().rings([ring(.0115, .0220, 6), ring(.0120, .0212, 6), ring(.0120, .0160, 6), ring(.0115, .0152, 6)], close=True).fill(circle(.0115, 6, (x, y)), [], s.top(.0220)).made(kit, "foot nut", "Prop_StainlessSatin", lods, wear=False)


def strip(kit, name, slot, points, width, thick, lods="0", across=Vector((0., 1., 0.)), wear=True, kind=None):
    """A bent sheet: points is its middle line, across the direction it is wide in."""
    points = [Vector(p) for p in points]
    across = Vector(across).normalized() * width / 2.
    body, rows = Body(), []
    for i, p in enumerate(points):
        ahead = (points[min(i + 1, len(points) - 1)] - points[max(i - 1, 0)]).normalized()
        n = ahead.cross(across).normalized() * thick / 2.
        rows.append([body.mesh.verts.new(q) for q in (p - across - n, p + across - n, p + across + n, p - across + n)])
    for a, b in zip(rows, rows[1:]):
        for i in range(4): body.mesh.faces.new((a[i], a[(i + 1) % 4], b[(i + 1) % 4], b[i]))
    body.mesh.faces.new(rows[0][::-1])
    body.mesh.faces.new(rows[-1])
    bmesh.ops.recalc_face_normals(body.mesh, faces=body.mesh.faces[:])
    return body.made(kit, name, slot, lods, kind, wear=wear)
