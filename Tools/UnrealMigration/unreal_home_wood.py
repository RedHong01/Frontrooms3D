"""How a joiner's piece is put together, for the Unreal build only: boards with their own grain and their own end grain, mouldings cut to a
profile, panels that sit in a groove, and the iron that holds it (screws, nails, hinges, pulls).

Unity's box projection lays the grain of most woods across the board, because their pictures run sideways (only the walnut's runs up).
Here every board says which way it grew: along(obj, direction) and the picture follows it, also on a leg that stands askew; on a sawn end
the years show as lines.

Blender axes, metres. A board is made lying along x, its width along y and its thickness along z, and then moved by a matrix.
"""
import math
import random

import bmesh
from mathutils import Matrix, Vector

import kitlib
import unreal_shapes as s
from unreal_shapes import Body, cable, rounded, tell
from unreal_wear import REACH, TOUCHED, WORN, own, shrunk, worn

UPRIGHT = ("Prop_WoodWalnut", "Prop_Chipboard", "Prop_Hardboard")      # pictures whose grain runs up
LEVELS = ((0, "0"), (1, "1"))
STEEL, BRASS, HARDBOARD = "Prop_ChromeSatin", "Prop_Brass", "Prop_Hardboard"
kitlib.register_slot(STEEL, (.42, .41, .39), .35)
kitlib.register_slot(BRASS, (.42, .30, .12), .35)
kitlib.register_slot(HARDBOARD, (.20, .11, .06), .8)


def shift(at=(0., 0., 0.), rot=(0., 0., 0.)):
    """A place: first turned about x, then y, then z (degrees), then moved."""
    return Matrix.Translation(at) @ Matrix.Rotation(math.radians(rot[2]), 4, "Z") @ Matrix.Rotation(math.radians(rot[1]), 4, "Y") @ Matrix.Rotation(math.radians(rot[0]), 4, "X")


def standing(at, turn=0.):
    """A board's place when it grows upwards: its width along x, its face to -y."""
    return Matrix.Translation(at) @ Matrix.Rotation(math.radians(turn), 4, "Z") @ Matrix(((0., -1., 0., 0.), (0., 0., -1., 0.), (1., 0., 0., 0.), (0., 0., 0., 1.)))


def facing(at, turn=0.):
    """A board's place when it grows sideways and shows its face to -y: its width upwards."""
    return Matrix.Translation(at) @ Matrix.Rotation(math.radians(turn), 4, "Z") @ Matrix.Rotation(math.pi / 2., 4, "X")


def grain(kit):
    """From now on the kit lays the grain as the boards say."""
    if getattr(kit, "fr_grained", False): return kit
    plain = kit._uv_metres

    def metres(obj):
        if "fr_along" not in obj: return plain(obj)
        slot = obj.data.materials[0].name.split(".")[0]
        up = slot.replace("_Worn", "") in UPRIGHT
        g, b = Vector(obj["fr_along"]).normalized(), Vector(obj["fr_across"])
        b = (b - g * b.dot(g)).normalized()
        c = g.cross(b)
        du, dv = obj.get("fr_uv_offset", (0., 0.))
        pith, scale, round_ = Vector(obj["fr_pith"]), obj.get("fr_scale", 1.), obj.get("fr_round", 0.)
        mesh = bmesh.new()
        mesh.from_mesh(obj.data)
        layer = mesh.loops.layers.uv.verify()
        spin = obj.matrix_world.to_3x3()
        line = obj.get("fr_path")
        if line:
            line = [Vector(line[k:k + 3]) for k in range(0, len(line), 3)]
            runs, far = [], 0.
            for p, q in zip(line, line[1:]):
                runs.append((p, (q - p).normalized(), (q - p).length, far))
                far += (q - p).length
            for face in mesh.faces:
                n = (spin @ face.normal).normalized()
                mid = obj.matrix_world @ face.calc_center_median()
                start, d, _, far = min(runs, key=lambda run: (mid - run[0] - run[1] * max(0., min(run[2], (mid - run[0]).dot(run[1])))).length)
                side, ref, base = n.cross(d), obj.get("fr_ref"), None
                for loop in face.loops:
                    p = obj.matrix_world @ loop.vert.co
                    x, y = (far + (p - start).dot(d)) * scale + du, p.dot(side) * scale + dv
                    if ref:
                        # A round rod in a bend: the picture is laid round it.
                        e = (Vector(ref) - d * Vector(ref).dot(d)).normalized()
                        out = p - start - d * (p - start).dot(d)
                        a = math.atan2(out.dot(d.cross(e)), out.dot(e))
                        if base is None: base = a
                        while a - base > math.pi: a -= 2. * math.pi
                        while base - a > math.pi: a += 2. * math.pi
                        y = a * round_ + dv
                    loop[layer].uv = (y, x) if up else (x, y)
            mesh.to_mesh(obj.data)
            mesh.free()
            return
        plank = None
        if slot.startswith("Prop_PinePallet"):
            pts = [obj.matrix_world @ v.co for v in mesh.verts]
            spans = [[f(p.dot(axis) for p in pts) for f in (min, max)] for axis in (g, b, c)]
            pitch, k = 1.4 / 11., int(du * 977.) % 11
            plank = ((k + .5) * pitch, [(lo + hi) / 2. for lo, hi in spans], [min(1., .114 / max(hi - lo, 1e-6)) for lo, hi in spans], .232 + .7 * (int(dv * 977.) % 2) - spans[0][0])
        for face in mesh.faces:
            n = (spin @ face.normal).normalized()
            end = abs(n.dot(g)) > .72
            if plank:
                middle, mids, shrink, start = plank
                wide = abs(n.dot(c)) >= abs(n.dot(b))
                for loop in face.loops:
                    p = obj.matrix_world @ loop.vert.co
                    x, y, z = p.dot(g), p.dot(b), p.dot(c)
                    if end: loop[layer].uv = (pith.z + .05 * (z - mids[2]), middle + (y - mids[1]) * shrink[1] * .9)
                    elif wide: loop[layer].uv = (x + start, middle + (y - mids[1]) * shrink[1])
                    else: loop[layer].uv = (x + start + .07, middle + (z - mids[2]) * shrink[2])
                continue
            base = None
            for loop in face.loops:
                p = obj.matrix_world @ loop.vert.co
                x, y, z = p.dot(g), p.dot(b), p.dot(c)
                if end:
                    r = math.hypot(y - pith.x, z - pith.y)
                    x, y = pith.z + .012 * y, r * 1.35
                elif round_:
                    a = math.atan2(z - obj["fr_mid"][1], y - obj["fr_mid"][0])
                    if base is None: base = a
                    while a - base > math.pi: a -= 2. * math.pi
                    while base - a > math.pi: a += 2. * math.pi
                    y = a * round_
                else: y = y if abs(n.dot(c)) >= abs(n.dot(b)) else z + .31
                x, y = x * scale + du, y * scale + dv
                loop[layer].uv = (y, x) if up else (x, y)
        mesh.to_mesh(obj.data)
        mesh.free()

    kit._uv_metres, kit.fr_grained, kit.fr_boards = metres, True, 0
    return kit


def along(kit, obj, direction, across=None, scale=1., round_=0., mid=(0., 0.)):
    """Which way a board grew, in the model's axes; across: the direction of its width. Every board comes from another place in the tree."""
    g = Vector(direction).normalized()
    if across is None: across = g.orthogonal()
    name = obj.name.split(".")[0] + " " + str(obj.get("fr_tree", ""))
    dice = random.Random(kit.name + name)
    obj["fr_along"], obj["fr_across"] = list(g), list(Vector(across))
    obj["fr_uv_offset"] = [dice.uniform(0., 1.), dice.uniform(0., 1.)]
    obj["fr_pith"] = [dice.uniform(-.06, .06), dice.choice((-1., 1.)) * dice.uniform(.03, .09), dice.uniform(0., 1.)]
    if scale != 1.: obj["fr_scale"] = scale
    if round_: obj["fr_round"], obj["fr_mid"] = round_, list(mid)
    return obj


def timber(slot):
    return worn(slot) if slot in WORN else slot


def board(kit, name, slot, size, place, ease=.0018, lv=0, lods="0", cut=((0., 0.), (0., 0.)), taper=None, bow=0., warp=0., segments=1, kind=None, number=None, tree="", soft=None, wear=True):
    """A planed board: size (length, width, thickness), its edges broken by sandpaper (ease). cut: how far each end leans, per metre of
    width and of thickness. taper: width and thickness at the far end. bow: how far its middle comes up, warp: its far end turned (degrees)."""
    length, width, thick = size
    steps = (3, 1, 1)[lv]
    soft = soft if soft is not None else ease * .6
    w1, t1 = taper or (width, thick)
    body, rings = Body(), []
    marks = [(0., soft)] + ([(soft / length, 0.)] if lv < 2 else []) + [(k / segments, 0.) for k in range(1, segments)] + ([(1. - soft / length, 0.)] if lv < 2 else []) + [(1., soft)]
    if lv: marks = [(k / segments, 0.) for k in range(segments + 1)]             # from farther away a broken edge is thinner than a pixel
    for t, inset in marks:
        w, d = width + (w1 - width) * t, thick + (t1 - thick) * t
        ring, x = [], length * (t - .5)
        turn = math.radians(warp) * t
        for y, z in rect(-w / 2., -d / 2., w / 2., d / 2.) if lv else rounded(w - 2. * inset, d - 2. * inset, max(ease - inset * .5, 2e-5), steps):
            lean = (cut[0][0] * y + cut[0][1] * z) * (1. - t) + (cut[1][0] * y + cut[1][1] * z) * t
            y, z = y * math.cos(turn) - z * math.sin(turn), y * math.sin(turn) + z * math.cos(turn)
            ring.append(place @ Vector((x + lean, y, z + bow * (1. - (2. * t - 1.) ** 2))))
        rings.append(ring)
    obj = finish(kit, name, slot, body, rings, place, lods, kind, number, tree)
    if not wear or lv and length * width < .035: obj["fr_wear"] = False
    return obj


def cap(body, row):
    """The flat end of a bar, with the frame unreal_wear.py wants. What it makes itself folds over where the corners are round."""
    at = [v.co.copy() for v in row]
    n = len(at)
    normal = sum((at[i].cross(at[(i + 1) % n]) for i in range(n)), Vector())
    area, around = normal.length / 2., sum((at[i] - at[i - 1]).length for i in range(n))
    width = 2. * area / max(around, 1e-9)
    if area < 1.4e-4 or width < .0022: return body.mesh.faces.new(row)
    if any((at[i] - at[i - 1]).cross(at[(i + 1) % n] - at[i]).dot(normal) < -1e-12 for i in range(n)):
        # The end of a grooved board is not seen; it goes without.
        body.mesh.faces.new(row)[body.mesh.faces.layers.int["fr_ring"]] = 2
        return
    normal.normalize()
    a = (at[1] - at[0]).normalized(); b = normal.cross(a)
    inner = shrunk([((p - at[0]).dot(a), (p - at[0]).dot(b)) for p in at], min(REACH, .36 * width))
    mesh = body.mesh
    ring = mesh.faces.layers.int.get("fr_ring") or mesh.faces.layers.int.new("fr_ring")
    near = mesh.verts.layers.float.get("fr_near") or mesh.verts.layers.float.new("fr_near")
    made, spots = [], {}
    for u, v in inner:
        key = (round(u, 6), round(v, 6))
        if key not in spots:
            spots[key] = mesh.verts.new(at[0] + a * u + b * v)
            spots[key][near] = 1.
        made.append(spots[key])
    for i in range(n):
        j = (i + 1) % n
        f = mesh.faces.new((row[i], row[j], made[i]) if made[i] is made[j] else (row[i], row[j], made[j], made[i]))
        f[ring] = 1
    middle = [v for i, v in enumerate(made) if v is not made[i - 1]]
    if len(middle) > 2: mesh.faces.new(middle)[ring] = 2


def finish(kit, name, slot, body, rings, place, lods, kind=None, number=None, tree="", spin=None):
    layers = body.mesh.faces.layers.int, body.mesh.verts.layers.float
    for layer, key in zip(layers, ("fr_ring", "fr_near")):             # before the points: a new layer makes those that are there unusable
        if not layer.get(key): layer.new(key)
    rows = [[body.mesh.verts.new(p) for p in ring] for ring in rings]
    n = len(rows[0])
    for a, b in zip(rows, rows[1:]):
        for i in range(n):
            j = (i + 1) % n
            body.mesh.faces.new((a[i], a[j], b[j], b[i]))
    cap(body, rows[0][::-1]); cap(body, rows[-1])
    bmesh.ops.recalc_face_normals(body.mesh, faces=body.mesh.faces[:])
    obj = body.made(kit, name, timber(slot), lods, kind, number)
    obj["fr_tree"] = tree
    grain(kit)
    turn = place.to_3x3()
    return along(kit, obj, turn @ Vector((1., 0., 0.)), turn @ Vector((0., 1., 0.)))


def moulding(kit, name, slot, profile, length, place, lv=0, lods="0", mitre=(0., 0.), kind=None, tree="", number=None, ease=0.):
    """A strip cut to a profile [(y, z), ...]. mitre: how far each end leans per metre of y; ease: its ends are broken by sandpaper."""
    body, rings = Body(), []
    ys, zs = [p[0] for p in profile], [p[1] for p in profile]
    cy, cz, wide, thick = (min(ys) + max(ys)) / 2., (min(zs) + max(zs)) / 2., max(ys) - min(ys), max(zs) - min(zs)
    for t, e in ((0., ease), (ease / length, 0.), (1. - ease / length, 0.), (1., ease)) if ease else ((0., 0.), (1., 0.)):
        rings.append([place @ Vector((length * (t - .5) + mitre[t > .5] * y, cy + (y - cy) * (1. - 2. * e / wide), cz + (z - cz) * (1. - 2. * e / thick))) for y, z in profile])
    return finish(kit, name, slot, body, rings, place, lods, kind, number, tree)


def sheet(kit, name, slot, outline, holes, plane, thick, lv=0, lods="0", ease=.0008, out=0., grown=(1., 0.), scale=1., kind=None, tree="", wear=True, back=True, number=None):
    """A flat piece with an outline and openings (functions of an inset, as Body.fill wants them): rounds on both faces, walls between."""
    body, steps = Body(), (2, 1, 1)[lv]
    for loops, inward in (([outline], False), (holes, True)):
        for loop in loops:
            sign = -1. if inward else 1.
            at = lambda d, loop=loop, sign=sign: loop(d)
            ring = [[plane(u, v, out - ease * (1. - math.cos(a))) for u, v in at(ease * (1. - math.sin(a)))] for a in (math.pi / 2. * k / steps for k in range(steps + 1))]
            low = [[plane(u, v, out - thick + ease * (1. - math.cos(a))) for u, v in at(ease * (1. - math.sin(a)))] for a in (math.pi / 2. * k / steps for k in range(steps, -1, -1))]
            body.rings(ring + low if back else ring + [[plane(u, v, out - thick) for u, v in at(0.)]], inward=inward)
    pulled = [(lambda d, h=h: h(ease + d)) for h in holes]
    body.fill(lambda d: outline(ease + d), pulled, plane, out)
    if back: body.fill(lambda d: outline(ease + d), pulled, lambda u, v, w=0.: plane(u, v, -w), thick - out)
    obj = body.made(kit, name, timber(slot), lods, kind, number, wear)
    obj["fr_tree"] = tree
    grain(kit)
    o = plane(0., 0., 0.)
    return along(kit, obj, plane(grown[0], grown[1], 0.) - o, plane(-grown[1], grown[0], 0.) - o, scale)


def fibre(kit, name, size, place, thick=.0032, lv=0, lods="0", slot=HARDBOARD, scale=7., holes=()):
    """Hardboard or chipboard: the picture's flakes at the size of fibres. size: along x and y of the place."""
    w, h = size
    body = Body()
    plane = lambda u, v, o=0.: place @ Vector((u, v, o))
    line = lambda d: rounded(w - 2. * d, h - 2. * d, .0004, 1)
    body.rings([[plane(u, v, 0.) for u, v in line(0.)], [plane(u, v, -thick) for u, v in line(0.)]])
    body.fill(line(0.), list(holes), plane, 0.).fill(line(0.), list(holes), lambda u, v, o=0.: plane(u, v, -o), thick)
    obj = body.made(kit, name, slot, lods, wear=False)
    grain(kit)
    turn = place.to_3x3()
    return along(kit, obj, turn @ Vector((1., 0., 0.)), turn @ Vector((0., 1., 0.)), scale)


def turned(kit, name, slot, profile, place, sides=32, lods="0", kind=None, tree="", wear=True, caps=(True, True), number=None):
    """Turned on a lathe: profile (radius, height) from the foot up; the place's z is its axis."""
    body = Body()
    ring, _ = body.mesh.faces.layers.int.new("fr_ring"), body.mesh.verts.layers.float.new("fr_near")
    rows = [[body.mesh.verts.new(place @ Vector((r * math.cos(a), r * math.sin(a), z))) for a in (2. * math.pi * k / sides for k in range(sides))] for r, z in profile]
    ways = [math.atan2(b[1] - a[1], b[0] - a[0]) for a, b in zip(profile, profile[1:])]
    bend = lambda k: math.degrees((ways[k] - ways[k - 1] + math.pi) % (2. * math.pi) - math.pi) if 0 < k < len(ways) else 0.
    for k, (a, b) in enumerate(zip(rows, rows[1:])):
        # A step that bends out as much as it bends in is neither an edge nor a corner. unreal_wear.py would decide that for each of its
        # faces alone, by the last digit, and a ring of dashes would come of it.
        level = math.dist(profile[k], profile[k + 1]) < .0035 and min(abs(bend(k)), abs(bend(k + 1))) > 6. and abs(bend(k) + bend(k + 1)) < 14.
        for i in range(sides):
            j = (i + 1) % sides
            face = body.mesh.faces.new((a[i], a[j], b[j], b[i]))
            if level: face[ring] = 2
    if caps[0]: body.mesh.faces.new(rows[0][::-1])
    if caps[1]: body.mesh.faces.new(rows[-1])
    wood = slot in WORN
    obj = body.made(kit, name, timber(slot), lods, kind, number, wear)
    obj["fr_tree"] = tree
    if slot.startswith(kitlib.WOOD_PREFIXES):
        grain(kit)
        axis, side = place.to_3x3() @ Vector((0., 0., 1.)), place.to_3x3() @ Vector((1., 0., 0.))
        g = axis.normalized(); b = (side - g * side.dot(g)).normalized(); c = g.cross(b)
        o = place.translation
        along(kit, obj, axis, side, 1., max(r for r, _ in profile), (o.dot(b), o.dot(c)))
    return obj


# ------------------------------------------------------------ iron
def screw(kit, plane, at, radius=.0042, slot=STEEL, lv=0, lods="0", turn=20., round_=True, cross=False, sunk=.0003, name="screw"):
    """The head of a screw with its slot. round_: it stands on the wood; else it lies level in a cone."""
    if lv > 0:
        tell(Body().fill([(at[0] + radius * math.cos(a), at[1] + radius * math.sin(a)) for a in (2. * math.pi * k / 6 for k in range(6))], [], plane, .0004).made(kit, name, slot, lods, wear=False), lods)
        return
    sides, c, n = 14, math.cos(math.radians(turn)), math.sin(math.radians(turn))
    rings = [(1., 0.), (.97, .30), (.80, .44), (.46, .55)] if round_ else [(1., .0), (.93, .03), (.62, .03), (.46, .03)]
    body = Body()
    body.rings([[plane(at[0] + radius * r * math.cos(a), at[1] + radius * r * math.sin(a), radius * h - (0. if round_ else sunk)) for a in (2. * math.pi * k / sides for k in range(sides))] for r, h in rings[::-1]])
    top = radius * rings[-1][1] - (0. if round_ else sunk)
    body.fill([(at[0] + radius * rings[-1][0] * math.cos(a), at[1] + radius * rings[-1][0] * math.sin(a)) for a in (2. * math.pi * k / sides for k in range(sides))], [], plane, top)
    body.made(kit, name, slot, lods, wear=False)
    for swap in (False, True) if cross else (False,):
        cc, nn = (-n, c) if swap else (c, n)
        bar = [(-radius * (.62 if cross else .96), -radius * .11), (radius * (.62 if cross else .96), -radius * .11), (radius * (.62 if cross else .96), radius * .11), (-radius * (.62 if cross else .96), radius * .11)]
        Body().fill([(at[0] + u * cc - v * nn, at[1] + u * nn + v * cc) for u, v in bar], [], plane, top + .00012).made(kit, name + " slot", worn("Prop_SteelBlack"), lods, wear=False)


def nail(kit, plane, at, radius=.0028, slot=STEEL, lods="0", up=.0006):
    sides = 8
    ring = lambda r: [(at[0] + r * math.cos(a), at[1] + r * math.sin(a)) for a in (2. * math.pi * k / sides for k in range(sides))]
    Body().rings([[plane(u, v, up) for u, v in ring(radius * .8)], [plane(u, v, 0.) for u, v in ring(radius)]]).fill(ring(radius * .8), [], plane, up).made(kit, "nail", slot, lods, wear=False)


def plug(kit, slot, plane, at, radius=.0052, lods="0", tree="", up=.0004, turn=35.):
    """A wooden plug over a screw: a little proud, its grain never quite with the board's."""
    ring = lambda r: [(at[0] + r * math.cos(a), at[1] + r * math.sin(a)) for a in (2. * math.pi * k / 16 for k in range(16))]
    body = Body().rings([[plane(u, v, up) for u, v in ring(radius - .0006)], [plane(u, v, up * .3) for u, v in ring(radius)], [plane(u, v, -.0004) for u, v in ring(radius)]])
    body.fill(ring(radius - .0006), [], plane, up)
    obj = body.made(kit, "plug", timber(slot), lods, wear=False)
    obj["fr_tree"] = tree
    grain(kit)
    o = plane(0., 0., 0.)
    along(kit, obj, plane(math.cos(math.radians(turn)), math.sin(math.radians(turn)), 0.) - o, plane(-math.sin(math.radians(turn)), math.cos(math.radians(turn)), 0.) - o)
    # The glue line around it.
    Body().fill(ring(radius + .0005), [], plane, .00008).made(kit, "glue line", worn("Prop_SteelBlack"), lods, wear=False)


def blob(kit, name, slot, points, plane, height, lods="0", rim=.35):
    """Something wet that dried on a surface: a soft edge, thickest inside it. points: its outline."""
    n = len(points)
    cx, cy = sum(p[0] for p in points) / n, sum(p[1] for p in points) / n
    ring = lambda k: [(cx + (u - cx) * k, cy + (v - cy) * k) for u, v in points]
    rings = [[plane(u, v, height * h) for u, v in ring(k)] for k, h in ((.55, 1.), (.84, .86), (.95, .48), (1., -.05))]
    body = Body().rings(rings)
    body.mesh.normal_update()
    ahead = plane(cx, cy, 1.) - plane(cx, cy, 0.)
    # Whichever way the plane is handed, it faces outwards.
    if sum(f.normal.dot(ahead) * f.calc_area() for f in body.mesh.faces) < 0.: bmesh.ops.reverse_faces(body.mesh, faces=body.mesh.faces[:])
    return body.fill(ring(.55), [], plane, height).made(kit, name, slot, lods, wear=False)


def drip(kit, name, slot, path, size, height, lods="0", across=(-1., -.62, 0., .62, 1.)):
    """Something wet that ran down and dried. path: (place, outward, sideways) from its top to its end, on whatever it ran over."""
    rows, last = [], len(path) - 1
    for k, (p, out, side) in enumerate(path):
        s = k / last
        wide = size * (.38 + .52 * max(0., 1. - s / .42) + .20 * max(0., 1. - abs(s - .88) / .30)) * max(0., 1. - (2. * s - 1.) ** 10) ** .5
        thick = height * (.75 + .60 * math.exp(-((s - .88) / .12) ** 2)) * max(0., 1. - (2. * s - 1.) ** 12) ** .5
        rows.append([p + side * (wide * x) + out * (thick * (1. - x * x) ** .5 - .0002 * (abs(x) > .99 or k in (0, last))) for x in across])
    body = Body()
    rows = [[body.mesh.verts.new(p) for p in row] for row in rows]
    for a, b in zip(rows, rows[1:]):
        for i in range(len(across) - 1):
            if len({tuple(round(c, 7) for c in v.co) for v in (a[i], a[i + 1], b[i + 1], b[i])}) < 3: continue
            body.mesh.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
    body.mesh.normal_update()
    middle = path[last // 2][1]
    if sum(f.normal.dot(middle) * f.calc_area() for f in body.mesh.faces) < 0.: bmesh.ops.reverse_faces(body.mesh, faces=body.mesh.faces[:])
    return body.made(kit, name, slot, lods, wear=False)


def splash(dice, at, size, arms=9, stretch=1., rough=.28, turn=0.):
    """The outline of a drop."""
    c, n = math.cos(turn), math.sin(turn)
    waves = [(k, dice.uniform(0., 6.28), dice.uniform(0., rough) / k) for k in (2, 3, 5)]
    out = []
    for i in range(arms):
        a = 2. * math.pi * i / arms
        r = size * (1. + sum(w * math.sin(k * a + p) for k, p, w in waves))
        u, v = r * math.cos(a) * stretch, r * math.sin(a)
        out.append((at[0] + u * c - v * n, at[1] + u * n + v * c))
    return out


# ------------------------------------------------------------ cabinet making
def poly(points, hole=False):
    """An outline (against the clock) as a function of how far to go into the face; hole: the face lies outside it."""
    pts = [Vector((p[0], p[1])) for p in points]
    n = len(pts)
    inward = []
    for i in range(n):
        d = pts[(i + 1) % n] - pts[i]
        d = d / max(d.length, 1e-9)
        inward.append(Vector((-d.y, d.x)))
    shifts = []
    for i in range(n):
        a, b = inward[i - 1], inward[i]
        k = 1. / max(.45, 1. + a.dot(b))
        shifts.append((a + b) * k)
    sign = -1. if hole else 1.
    return lambda d=0.: [(p.x + m.x * d * sign, p.y + m.y * d * sign) for p, m in zip(pts, shifts)]


def rect(u0, v0, u1, v1): return [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]


def arc(cx, cy, rx, ry, a0, a1, n): return [(cx + rx * math.cos(a), cy + ry * math.sin(a)) for a in (math.radians(a0 + (a1 - a0) * k / n) for k in range(n + 1))]


def edge(thick, e, steps=2, back=None):
    """The edge of a board as plate() wants it: round in front, and behind."""
    b = e if back is None else back
    a = [math.pi / 2. * k / steps for k in range(steps + 1)]
    return [(e * (1. - math.sin(x)), -e * (1. - math.cos(x))) for x in a] + [(b * (1. - math.cos(x)), -thick + b * (1. - math.sin(x))) for x in a]


def plate(kit, name, slot, loop, plane, profile, lv=0, lods="0", grown=(0., 1.), tree="", kind=None, number=None, back=True, scale=1., wear=True, out=0., plain=False):
    """A flat piece with any outline. profile: [(how far into the outline, out of the plane), ...] from its face to its back."""
    loop = loop if callable(loop) else poly(loop)
    body, line = Body(), loop(0.)
    # From farther away only what is large shows where its edges are worn.
    if lv and abs(sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(line, line[1:] + line[:1]))) < .07: wear, plain = False, True
    body.rings([[plane(u, v, out + o) for u, v in loop(i)] for i, o in profile])
    (i0, o0), (i1, o1) = profile[0], profile[-1]
    body.fill(loop(i0) if plain else lambda d: loop(i0 + d), [], plane, out + o0)
    if back: body.fill(lambda d: loop(i1 + d), [], lambda u, v, w=0.: plane(u, v, -w), -(out + o1))
    obj = body.made(kit, name, timber(slot), lods, kind, number, wear)
    obj["fr_tree"] = tree
    grain(kit)
    o = plane(0., 0., 0.)
    return along(kit, obj, plane(grown[0], grown[1], 0.) - o, plane(-grown[1], grown[0], 0.) - o, scale)


def slab(kit, name, slot, low, high, grow, lv=0, lods="0", ease=.0014, **more):
    """A board between two corners that grew along x, y or z."""
    low, high = Vector(low), Vector(high)
    size = high - low
    g = "xyz".index(grow)
    w, t = sorted((k for k in range(3) if k != g), key=lambda k: -size[k])
    unit = lambda k: Vector([float(k == i) for i in range(3)])
    x, y = unit(g), unit(w)
    z = x.cross(y)
    place = Matrix.Translation((low + high) / 2.) @ Matrix((x, y, z)).transposed().to_4x4()
    return board(kit, name, slot, (size[g], size[w], size[t]), place, min(ease, size[t] * .3), lv, lods, **more)


def swept(kit, name, slot, points, profile, plane, lv=0, lods="0", closed=True, tree="", kind=None, wear=True):
    """A moulding along a line, mitred at its corners. profile: [(to the right of the way, out of the plane), ...], a closed outline."""
    pts = [Vector((p[0], p[1])) for p in points]
    n = len(pts)
    way = lambda a, b: (b - a).normalized()
    rings = []
    for i in range(n):
        before = way(pts[i - 1], pts[i]) if closed or i else way(pts[0], pts[1])
        after = way(pts[i], pts[(i + 1) % n]) if closed or i < n - 1 else before
        a, b = Vector((before.y, -before.x)), Vector((after.y, -after.x))
        m = (a + b) / max(.30, 1. + a.dot(b))
        rings.append([plane(pts[i].x + m.x * p, pts[i].y + m.y * p, q) for p, q in profile])
    body = Body()
    rows = [[body.mesh.verts.new(p) for p in ring] for ring in rings]
    k = len(profile)
    for a, b in zip(rows, rows[1:] + (rows[:1] if closed else [])):
        for i in range(k): body.mesh.faces.new((a[i], a[(i + 1) % k], b[(i + 1) % k], b[i]))
    if not closed: body.mesh.faces.new(rows[0][::-1]); body.mesh.faces.new(rows[-1])
    bmesh.ops.recalc_face_normals(body.mesh, faces=body.mesh.faces[:])
    obj = body.made(kit, name, timber(slot), lods, kind, None, wear and not lv)
    obj["fr_tree"] = tree
    grain(kit)
    path = [plane(p.x, p.y, 0.) for p in pts] + ([plane(pts[0].x, pts[0].y, 0.)] if closed else [])
    along(kit, obj, path[1] - path[0])
    obj["fr_path"] = [c for p in path for c in p]
    return obj


def dots(kit, name, slot, plane, points, radius, lods="0", sides=8, out=.00015, tall=1.):
    """Many small flat things in one: pin holes, nail heads, staples."""
    body = Body()
    ahead = plane(0., 0., 1.) - plane(0., 0., 0.)
    for u, v in points:
        f = body.mesh.faces.new([body.mesh.verts.new(plane(u + radius * math.cos(a), v + radius * tall * math.sin(a), out)) for a in (2. * math.pi * (k + .5) / sides for k in range(sides))])
        f.normal_update()
        if f.normal.dot(ahead) < 0.: f.normal_flip()
    return body.made(kit, name, slot, lods, wear=False)


def staples(kit, plane, points, lods="0", slot=STEEL, size=(.0105, .0011)):
    """points: (u, v, upright)."""
    body = Body()
    ahead = plane(0., 0., 1.) - plane(0., 0., 0.)
    for u, v, upright in points:
        a, b = (size[1] / 2., size[0] / 2.) if upright else (size[0] / 2., size[1] / 2.)
        low = [body.mesh.verts.new(plane(u + x * a * 1.1, v + y * b * 1.1, 0.)) for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        high = [body.mesh.verts.new(plane(u + x * a, v + y * b, .0007)) for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        for i in range(4): body.mesh.faces.new((low[i], low[(i + 1) % 4], high[(i + 1) % 4], high[i]))
        f = body.mesh.faces.new(high); f.normal_update()
    bmesh.ops.recalc_face_normals(body.mesh, faces=body.mesh.faces[:])
    for f in body.mesh.faces:
        f.normal_update()
        if f.normal.dot(ahead) < -.5: f.normal_flip()
    return body.made(kit, "staples", slot, lods, wear=False)


def around(u0, v0, u1, v1, step, dice, inset=.006):
    """Where staples go along the border of a back panel, by hand and in a hurry."""
    out = []
    for a, b, fixed, upright in ((u0, u1, v0 + inset, False), (u0, u1, v1 - inset, False), (v0, v1, u0 + inset, True), (v0, v1, u1 - inset, True)):
        n = max(2, round((b - a) / step))
        for k in range(n + 1):
            t = a + .018 + (b - a - .036) * k / n + dice.uniform(-.012, .012)
            f = fixed + dice.uniform(-.0015, .0015)
            out.append((f, t, True) if upright else (t, f, False))
    return out


def door(kit, tree, slot, plane, size, lv=0, lods="0", at=(0., 0.), thick=.019, out=.010, rail=.057, top=None, rise=0., spring=None, lip=.006, glass=None, field=True, bead=.009, ogee=True):
    """A framed door: two stiles, two rails between them, a sticking round the opening, and a raised panel or a pane in its groove.
    out: how far its face stands before the plane. rise: of the arch at the head of the opening; spring: where it starts below the rail."""
    w, h = size
    cu, cv = at
    u0, u1, v0, v1 = cu - w / 2., cu + w / 2., cv - h / 2., cv + h / 2.
    top = top or rail
    a0, a1, b0, b1 = u0 + rail, u1 - rail, v0 + rail, v1 - top
    steps = (10, 6)[lv]
    face = lambda u, v, o=0.: plane(u, v, out + o)
    line, flush = edge(thick, .0005, 1), dict(back=False, wear=False)        # glued flush: the lacquer does not chip along a joint
    plate(kit, "stile", slot, rect(u0 + lip, v0 + lip, a0, v1 - lip), face, line, lv, lods, tree=tree + "l", **flush)
    plate(kit, "stile", slot, rect(a1, v0 + lip, u1 - lip, v1 - lip), face, line, lv, lods, tree=tree + "r", **flush)
    plate(kit, "rail", slot, rect(a0, v0 + lip, a1, b0), face, line, lv, lods, grown=(1., 0.), tree=tree + "b", **flush)
    if rise:
        spring = b1 - rise if spring is None else spring
        k15, s15 = math.cos(math.radians(14.)), math.sin(math.radians(14.))
        head = [((a0 + a1) / 2. + x / k15, spring + (y - rise * s15) / (1. - s15)) for x, y in arc(0., 0., (a1 - a0) / 2., rise, 166., 14., steps)] if rise >= .08 else [(a0 + (a1 - a0) * k / steps, spring + rise * (1. - (2. * k / steps - 1.) ** 2)) for k in range(steps + 1)]
        plate(kit, "rail", slot, poly(head + [(a1, v1 - lip), (a0, v1 - lip)]), face, line, lv, lods, grown=(1., 0.), tree=tree + "t", plain=True, **flush)
        hole = [(a0, b0), (a1, b0)] + head[::-1]
    else:
        plate(kit, "rail", slot, rect(a0, b1, a1, v1 - lip), face, line, lv, lods, grown=(1., 0.), tree=tree + "t", **flush)
        hole = rect(a0, b0, a1, b1)
    if lip:
        # Its outer edge: an ogee on a door that laps over its frame, a small round on one that lies in it.
        L = lip
        if ogee: shape = [(0., -.0003), (L * .14, -.0003), (L * .20, -.0012), (L * .42, -.0017), (L * .66, -.0030), (L * .84, -.0052), (L, -.0068), (L, -thick), (0., -thick)]
        else: shape = [(0., -.0003), (L * .62, -.0003), (L * .90, -.0009), (L, -.0024), (L, -thick), (0., -thick)]
        if lv: shape = [(0., -.0003), (L * .2, -.0006), (L, -.0068 if ogee else -.0022), (L, -thick), (0., -thick)]
        swept(kit, "edge", slot, rect(u0 + lip, v0 + lip, u1 - lip, v1 - lip), shape, face, lv, lods, tree=tree)
    shape = [(0., -.0004), (-.0016, -.0006), (-.0022, -.0019), (-.0044, -.0025), (-.0066, -.0042), (-.0080, -.0066), (-bead, -.0074), (-bead, -thick + .002), (0., -thick + .002)]
    if lv: shape = [(0., -.0004), (-.0030, -.0022), (-bead, -.0074), (-bead, -.0130), (0., -.0130)]
    swept(kit, "sticking", slot, hole, shape, face, lv, lods, tree=tree)
    inner = poly(hole)
    if glass:
        body = Body()
        for sign in (1., -1.): body.fill(inner(bead - .002), [], (lambda u, v, o=0.: face(u, v, o)) if sign > 0 else (lambda u, v, o=0.: face(u, v, -o)), -.0098 if sign > 0 else .0128)
        body.made(kit, "pane", glass, lods, wear=False)
        # Behind the glass a quarter round holds it.
        if lv == 0: swept(kit, "glass stop", slot, inner(0.), [(0., -thick + .002), (-.0085, -.0132), (-.0085, -.0150), (-.0030, -.0205), (0., -.0205)], face, lv, lods, tree=tree, wear=False)
    elif field:
        wide = min(.034, .22 * (a1 - a0))
        shape = [(wide + .0020, -.0024), (wide + .0010, -.0028), (wide, -.0044), (wide - .0006, -.0058), (.0025, -.0112), (0., -.0114), (0., -.0150)]
        if lv: shape = [(wide + .0015, -.0024), (wide, -.0050), (0., -.0114), (0., -.0150)]
        plate(kit, "panel", slot, lambda d: inner(bead - .0030 + d), face, shape, lv, lods, tree=tree, back=False)
    return hole


def ellipse(a, b, n): return [(a * math.cos(t), b * math.sin(t)) for t in (2. * math.pi * k / n for k in range(n))]


def bail(kit, plane, at, span=.076, lv=0, lods="0", slot=BRASS, style="oval", loose=False, name="pull", drop=.028, upright=False):
    """A cast bail on a stamped plate. loose: one end slipped out of its post, and it hangs."""
    turn = (lambda u, v: (at[0] + v, at[1] - u)) if upright else (lambda u, v: (at[0] + u, at[1] + v))
    flat = lambda u, v, o=0.: plane(*turn(u, v), o)
    if style == "oval":
        n = (26, 12)[lv]
        loop = lambda d: [(u, v - .0005) for u, v in ellipse(span / 2. + .0165 - d, .0182 - d, n)]
        shape = [(.0042, .0011), (.0034, .0019), (.0018, .0022), (.0006, .0014), (0., 0.)] if lv == 0 else [(.0020, .0018), (0., 0.)]
    else:
        # The bat: two wings, a point below, the top cut in between two horns.
        half = [(0., -.0225), (.006, -.0200), (.011, -.0165), (.019, -.0172), (.027, -.0150), (.034, -.0160), (.0405, -.0125), (.0450, -.0060), (.0500, -.0020), (.0530, .0040), (.0480, .0080), (.0440, .0135), (.0375, .0160),
                (.0300, .0140), (.0220, .0160), (.0150, .0135), (.0080, .0165)] if lv == 0 else [(0., -.022), (.012, -.0165), (.036, -.0155), (.053, .004), (.040, .0155), (.014, .0135)]
        k = (span / 2. + .0165) / .053
        pts = [(u * k, v) for u, v in half] + [(0., .0205)] + [(-u * k, v) for u, v in half[:0:-1]]
        loop = poly(pts)
        shape = [(.0022, .0015), (.0012, .0015), (.0004, .0010), (0., 0.)] if lv == 0 else [(.0010, .0014), (0., 0.)]
    plate(kit, name + " plate", slot, loop, flat, shape, lv, lods, back=False, wear=False)
    hu, hv = span / 2., .0050
    for side in (-1, 1):
        post = [(.0062, 0.), (.0058, .0016), (.0040, .0026), (.0036, .0080), (.0050, .0092), (.0056, .0112), (.0050, .0134), (.0030, .0146)] if lv == 0 else [(.0058, 0.), (.0042, .0100), (.0046, .0140)]
        o, x, y, z = flat(side * hu, hv, .0012), flat(1., 0.) - flat(0., 0.), flat(0., 1.) - flat(0., 0.), flat(0., 0., 1.) - flat(0., 0., 0.)
        turned(kit, name + " post", slot, post, Matrix.Translation(o) @ Matrix((x, y, z)).transposed().to_4x4(), (12, 6)[lv], lods, wear=False, caps=(False, True))
    # The bail: thin where it turns in its posts, a swelling in the middle with two rings.
    n = (20, 6)[lv]
    line = []
    for k in range(n + 1):
        t = k / n
        a = math.pi * t
        u, v = -hu * math.copysign(abs(math.cos(a)) ** .62, math.cos(a)), -drop * math.sin(a) ** .80
        line.append((u, hv + v, .0112 - .0044 * math.sin(a)))
    if loose:
        c, s_ = math.cos(math.radians(-64.)), math.sin(math.radians(-64.))
        line = [((u + hu) * c - (v - hv) * s_ - hu, (u + hu) * s_ + (v - hv) * c + hv, o * .9) for u, v, o in line]
    grow = lambda t: .0023 + .0019 * math.sin(math.pi * t) ** 2 + (.0009 if lv == 0 and min(abs(t - .36), abs(t - .64)) < .026 else 0.)
    cable(kit, name + " bail", slot, [flat(*p) for p in line], grow, (9, 5)[lv], lods, TOUCHED)


def knob(kit, plane, at, radius=.0145, lv=0, lods="0", slot=BRASS, missing=False):
    """A turned brass knob on a small rose; missing: only the hole of its screw is left."""
    x, y, z = plane(1., 0.) - plane(0., 0.), plane(0., 1.) - plane(0., 0.), plane(0., 0., 1.) - plane(0., 0., 0.)
    place = Matrix.Translation(plane(*at, 0.)) @ Matrix((x, y, z)).transposed().to_4x4()
    k = radius / .0145
    if missing:
        dots(kit, "screw hole", worn("Prop_SteelBlack"), plane, [at], .0024, lods, 10)
        return
    line = [(.0098, 0.), (.0096, .0014), (.0080, .0024), (.0052, .0036), (.0046, .0070), (.0056, .0116), (.0104, .0146), (.0138, .0176), (.0145, .0204), (.0136, .0232), (.0098, .0258), (.0040, .0270)]
    if lv: line = [(.0098, 0.), (.0050, .0040), (.0050, .0110), (.0140, .0176), (.0140, .0226), (.0060, .0268)]
    turned(kit, "knob", slot, [(r * k, h * k) for r, h in line], place, (17, 7)[lv], lods, TOUCHED, wear=False, caps=(False, True))


def hinge(kit, plane, at, high=.050, lv=0, lods="0", slot=BRASS, radius=.0036, leaf=0., leaf2=0.):
    """A butt hinge seen from outside: the barrel in three pieces with a tip at either end; leaf: width of the plate to its right, leaf2: to its left."""
    x, y, z = plane(1., 0.) - plane(0., 0.), plane(0., 1.) - plane(0., 0.), plane(0., 0., 1.) - plane(0., 0., 0.)
    place = Matrix.Translation(plane(at[0], at[1], radius * .55)) @ Matrix((z, x, y)).transposed().to_4x4()
    if lv == 0:
        line, h = [(.0010, -high / 2. - .0056), (.0026, -high / 2. - .0040), (.0016, -high / 2. - .0008)], high / 3.
        for k in range(3):
            a, b = -high / 2. + h * k, -high / 2. + h * (k + 1)
            line += [(radius, a + .0003), (radius, b - .0003)] + ([(radius * .78, b)] if k < 2 else [])
        line += [(.0016, high / 2. + .0008), (.0026, high / 2. + .0040), (.0010, high / 2. + .0056)]
    else: line = [(radius, -high / 2. - .004), (radius, high / 2. + .004)]
    turned(kit, "hinge", slot, line, place, (8, 5)[lv], lods, wear=False)
    for width, side in ((leaf, 1.), (leaf2, -1.)):
        if not width: continue
        c = at[0] + side * (width / 2. + .001)
        plate(kit, "hinge leaf", slot, lambda d, c=c, width=width: [(c + p, at[1] + q) for p, q in rounded(width - 2. * d, high * .98 - 2. * d, .0018, (3, 1)[lv])], plane, [(.0004, .0014), (0., .0010), (0., 0.)], lv, lods, back=False, wear=False)
        if lv == 0:
            heads = [(c + side * (.0016 if q else -.0014), at[1] + q * high) for q in (-.32, 0., .32)]
            dots(kit, "hinge screws", slot, plane, heads, .0025, lods, 9, .0018)
            for k, (u, v) in enumerate(heads):
                a = .6 + 1.9 * k
                c_, n_ = math.cos(a), math.sin(a)
                Body().fill([(u + p * c_ - q * n_, v + p * n_ + q * c_) for p, q in ((-.0023, -.0003), (.0023, -.0003), (.0023, .0003), (-.0023, .0003))], [], plane, .0019).made(kit, "screw slot", worn("Prop_SteelBlack"), lods, wear=False)


def keyhole(kit, plane, at, lods="0", slot=BRASS, core=True):
    """A cylinder lock, or the plate round an old keyhole."""
    x, y, z = plane(1., 0.) - plane(0., 0.), plane(0., 1.) - plane(0., 0.), plane(0., 0., 1.) - plane(0., 0., 0.)
    place = Matrix.Translation(plane(*at, 0.)) @ Matrix((x, y, z)).transposed().to_4x4()
    dark = worn("Prop_SteelBlack")
    if core:
        turned(kit, "lock", slot, [(.0108, 0.), (.0106, .0012), (.0094, .0019), (.0086, .0019), (.0084, .0010), (.0002, .0010)], place, 20, lods, wear=False, caps=(False, False))
        Body().fill([(at[0] + u, at[1] + v) for u, v in ((-.0007, -.0042), (.0007, -.0042), (.0007, .0042), (-.0007, .0042))], [], plane, .0012).made(kit, "keyway", dark, lods, wear=False)
    else:
        plate(kit, "escutcheon", slot, lambda d: [(at[0] + u, at[1] + v) for u, v in ellipse(.0082 - d, .0135 - d, 20)], plane, [(.0016, .0011), (.0006, .0008), (0., 0.)], 0, lods, back=False, wear=False)
        shape = arc(0., .0030, .0022, .0022, -60., 240., 10) + [(-.0010, -.0062), (.0010, -.0062)]
        Body().fill([(at[0] + u, at[1] + v) for u, v in shape], [], plane, .0013).made(kit, "keyway", dark, lods, wear=False)


LABELS = {"maker": (11, (.085, .17, .92, .835)), "rating": (12, (.03, .17, .97, .90)), "asset": (14, (.075, .285, .93, .72))}


def sticker(kit, plane, at, size, which="maker", lv=0, lods="0", turn=0., curl=.004):
    """A printed paper label of Unity's sheet, one corner of it loose."""
    kitlib.register_slot("Prop_Label", (.62, .55, .38), .7)
    cell, (x0, y0, x1, y1) = LABELS[which]
    u0, v0, u1, v1 = kitlib.Kit.atlas_cell(cell, 4, 4)
    u0, u1, v0, v1 = u0 + (u1 - u0) * x0, u0 + (u1 - u0) * x1, v1 - (v1 - v0) * y1, v1 - (v1 - v0) * y0
    n = (6, 1)[lv]
    c, s_ = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    mesh = bmesh.new()
    uv = mesh.loops.layers.uv.new("UVMap")
    rows = []
    for j in range(n + 1):
        row = []
        for i in range(n + 1):
            a, b = i / n, j / n
            x, y = (a - .5) * size[0], (b - .5) * size[1]
            up = .0003 + curl * max(0., a + b - 1.45) ** 2 * 3.
            row.append((mesh.verts.new(plane(at[0] + x * c - y * s_, at[1] + x * s_ + y * c, up)), (u0 + (u1 - u0) * a, v0 + (v1 - v0) * b)))
        rows.append(row)
    for a, b in zip(rows, rows[1:]):
        for i in range(n):
            quad = (a[i], a[i + 1], b[i + 1], b[i])
            f = mesh.faces.new([q[0] for q in quad])
            for loop, q in zip(f.loops, quad): loop[uv].uv = q[1]
    return tell(kit._new_object("label", mesh, "Prop_Label", "keep", "xz"), lods, wear=False)


def ply(kit, name, slot, pts, plane, thick, lv=0, lods="0", grown=(0., 1.), tree="", cross="Prop_WoodOak", layers=7, wear=True):
    """Plywood: two faces, and between them plies that lie this way and that, which shows on every sawn edge."""
    if lv: return plate(kit, name, slot, poly(pts), plane, edge(thick, .0010, 1), lv, lods, grown, tree, wear=False)
    t = thick / layers
    plate(kit, name, slot, poly(pts), plane, [(.0009, 0.), (.0002, -.0005), (0., -t)], 0, lods, grown, tree, back=False, wear=wear)
    plate(kit, name, slot, poly([(-u, v) for u, v in reversed(pts)]), lambda u, v, w=0.: plane(-u, v, -thick - w), [(.0009, 0.), (.0002, -.0005), (0., -t)], 0, lods, (-grown[0], grown[1]), tree + "back", back=False, wear=wear)
    loop = poly(pts)
    o = plane(0., 0., 0.)
    for odd in (1, 0):
        body = Body()
        for k in range(1, layers - 1):
            if k % 2 != odd: continue
            body.rings([[plane(u, v, -t * q) for u, v in loop(.0004 if odd else .0001)] for q in (k, k + 1)])
        obj = body.made(kit, name + " edge", timber(cross if odd else slot), lods, wear=False)
        obj["fr_tree"] = tree + str(odd)
        g = (-grown[1], grown[0]) if odd else grown
        along(kit, obj, plane(*g, 0.) - o, plane(-g[1], g[0], 0.) - o)


def crack(kit, plane, at, long, wide, turn, dice, lods="0", slot="Prop_SteelBlack"):
    """A split in a board: a thin dark wedge that wanders a little with the grain."""
    c, n_ = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    n, mid = 6, []
    drift = 0.
    for k in range(n + 1):
        drift += dice.uniform(-.0010, .0010) if k else 0.
        mid.append((long * k / n, drift, wide * (1. - k / n) ** .7 * dice.uniform(.7, 1.1)))
    body = Body()
    ahead = plane(0., 0., 1.) - plane(0., 0., 0.)
    rows = [[body.mesh.verts.new(plane(at[0] + x * c - (y + s_ * w / 2.) * n_, at[1] + x * n_ + (y + s_ * w / 2.) * c, .00018)) for s_ in (-1., 1.)] for x, y, w in mid]
    for a, b in zip(rows, rows[1:]):
        f = body.mesh.faces.new((a[0], b[0], b[1], a[1])); f.normal_update()
        if f.normal.dot(ahead) < 0.: f.normal_flip()
    return body.made(kit, "split", worn(slot), lods, wear=False)
