"""Cloth, for the Unreal build only: a painter's drop cloth that was folded up and pulled open again at one corner. The folded layers are
drawn; the top layer is a real piece of cloth that falls over them (Blender's cloth, the same in every export) and then gets its hem.

Unity's size and collision stay (Tools/Blender/frontrooms_kit/assets/trans_drop_cloth.py).
"""
import math
import random

import bmesh
import bpy
import numpy
from mathutils import Vector, noise
from mathutils.bvhtree import BVHTree

import kitlib
import unreal_shapes as s
from unreal_shapes import tell
from unreal_wear import use

MODELS = {"trans_drop_cloth": ("Kit_TransDropCloth", "AB")}
SMOOTH_ANGLE = 75.
CANVAS = "Prop_Canvas"
kitlib.register_slot(CANVAS, (.45, .38, .26), .95)


def grid(name, nu, nv, place):
    """A sheet as an object of its own, for the fall."""
    mesh = bmesh.new()
    rows = [[mesh.verts.new(place(i / nu, j / nv)) for i in range(nu + 1)] for j in range(nv + 1)]
    for a, b in zip(rows, rows[1:]):
        for i in range(nu): mesh.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
    data = bpy.data.meshes.new(name)
    mesh.to_mesh(data); mesh.free()
    obj = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(obj)
    return obj


def solid(name, mesh, thick=.004, friction=14.):
    """Something the cloth falls on."""
    data = bpy.data.meshes.new(name)
    mesh.to_mesh(data); mesh.free()
    obj = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(obj)
    obj.modifiers.new("hit", "COLLISION")
    obj.collision.thickness_outer, obj.collision.cloth_friction, obj.collision.damping = thick, friction, .6
    return obj


def fall(cloth, frames, mass=.30, bending=.6, held=None, own_hits=True, quality=7, apart=.0024):
    """Lets a sheet fall and returns where its points came to rest."""
    scene = bpy.context.scene
    scene.frame_start, scene.frame_end = 1, frames
    mod = cloth.modifiers.new("cloth", "CLOTH")
    c = mod.settings
    c.quality, c.mass, c.air_damping = quality, mass, 2.
    c.tension_stiffness = c.compression_stiffness = 22.
    c.shear_stiffness, c.bending_stiffness, c.bending_damping = 9., bending, .6
    if held:
        group = cloth.vertex_groups.new(name="held")
        group.add(held, 1., "REPLACE")
        c.vertex_group_mass = "held"
    mod.collision_settings.distance_min = .0022
    mod.collision_settings.collision_quality = 3
    mod.collision_settings.use_self_collision = own_hits
    mod.collision_settings.self_distance_min = apart
    mod.point_cache.frame_start, mod.point_cache.frame_end = 1, frames
    for k in range(1, frames + 1): scene.frame_set(k)
    done = cloth.evaluated_get(bpy.context.evaluated_depsgraph_get())
    points = [done.matrix_world @ v.co for v in done.data.vertices]
    scene.frame_set(1)
    return points


def crossed(sheets):
    """The points whose faces run through others. sheets: [(corners, faces, the point each corner belongs to)]"""
    corners, tris, owner = [], [], []
    for at, faces, own_ in sheets:
        base = len(corners)
        corners += at; owner += own_
        tris += [(base + f[0], base + f[k], base + f[k + 1]) for f in faces for k in range(1, len(f) - 1)]
    tree = BVHTree.FromPolygons(corners, tris, all_triangles=True)
    pairs = numpy.array(tree.overlap(tree), dtype=int).reshape(-1, 2)
    pairs = pairs[pairs[:, 0] < pairs[:, 1]]
    whose = numpy.array(owner)[numpy.array(tris)]
    a, b = whose[pairs[:, 0]], whose[pairs[:, 1]]
    apart = ~(a[:, :, None] == b[:, None, :]).any(axis=(1, 2))      # neighbours touch where they hang together
    return set(a[apart].ravel().tolist()) | set(b[apart].ravel().tolist())


def untangle(points, links, sheets, keep=lambda p: None, rounds=60):
    """Where a cloth runs through itself it is smoothed until it no longer does. links: each point's neighbours; sheets(points): as crossed
    wants them; keep: holds a point off what it lies on. Returns how many points still cross."""
    for turn in range(rounds):
        hit = crossed(sheets(points))
        if not hit: return 0
        for _ in range(1 + turn // 12): hit |= {q for k in hit for q in links[k]}
        old = [p.copy() for p in points]
        for k in hit:
            if links[k]: points[k] = old[k].lerp(sum((old[q] for q in links[k]), Vector()) / len(links[k]), .6)
        for k in hit: keep(points[k])
    return len(crossed(sheets(points)))


def sewn(kit, name, points, nu, nv, size, lv, lods, thick=.0016, hem=.018, slot=CANVAS, origin=(0., 0.), step=1, floor=.0, lifted=lambda p: False):
    """The fallen sheet as a cloth with two sides: thicker along its hem, with the row of stitches as a dent. size: of the sheet, metres."""
    us, vs = list(range(0, nu + 1, step)), list(range(0, nv + 1, step))
    if us[-1] != nu: us.append(nu)
    if vs[-1] != nv: vs.append(nv)
    at = lambda i, j: points[j * (nu + 1) + i]
    normal = lambda i, j: ((at(min(i + 1, nu), j) - at(max(i - 1, 0), j)).cross(at(i, min(j + 1, nv)) - at(i, max(j - 1, 0)))).normalized()
    mesh = bmesh.new()
    uv = mesh.loops.layers.uv.new("UVMap")
    sides = []
    for sign in (1., -1.):
        rows = []
        for j in vs:
            row = []
            for i in us:
                edge = min(i / nu * size[0], (nu - i) / nu * size[0], j / nv * size[1], (nv - j) / nv * size[1])
                t = thick * (1.9 if edge < hem else 1.)
                if lv == 0 and abs(edge - hem) < .6 * size[0] / nu: t *= .55
                p = at(i, j) + normal(i, j) * sign * t / 2.
                p.z = max(p.z, floor + (.0002 if sign < 0. else .0002 + t))
                row.append((mesh.verts.new(p), (origin[0] + i / nu * size[0], origin[1] + j / nv * size[1])))
            rows.append(row)
        sides.append(rows)

    def face(corners):
        made = mesh.faces.new([c[0] for c in corners])
        for loop, c in zip(made.loops, corners): loop[uv].uv = c[1]
    m, n = len(us) - 1, len(vs) - 1
    for rows, way in ((sides[0], 1), (sides[1], -1)):
        for j in range(n):
            for i in range(m):
                # Nobody sees the inside but along the hem and where it stands off what it lies on.
                if way < 0 and min(i, m - 1 - i, j, n - 1 - j) > 3 and not (min(i, m - 1 - i) * step < 16 and any(lifted(at(us[a], vs[b])) for a in (i, i + 1) for b in (j, j + 1))): continue
                face((rows[j][i], rows[j][i + 1], rows[j + 1][i + 1], rows[j + 1][i])[::way])
    border = [(0, i) for i in range(m)] + [(j, m) for j in range(n)] + [(n, i) for i in range(m, 0, -1)] + [(j, 0) for j in range(n, 0, -1)]
    for (a, b), (c, d) in zip(border, border[1:] + border[:1]): face((sides[1][a][b], sides[1][c][d], sides[0][c][d], sides[0][a][b]))
    return tell(kit._new_object(name, mesh, slot, "keep", "xz"), lods, wear=False)


def layers(kit, form, lv, lods, dice, count=7, width=.445, deep=.325, high=.088):
    """The folded part: every layer a fold at the front or at the back and soft ends where the cloth turns the other way."""
    top, each = 0., high / count
    nu, nv = ((16, 16), (8, 8))[lv]
    spread = [0., .004, .012, .026] + [.05 + .90 * i / (nu - 8) for i in range(nu - 7)] + [.974, .988, .996, 1.] if lv == 0 else [0., .014] + [.05 + .9 * i / (nu - 4) for i in range(nu - 3)] + [.986, 1.]
    for k in range(count):
        seed = 7.3 * k + (0. if form == "A" else 40.)
        dx, dy, grow = .006 * noise.noise(Vector((seed, 0., 0.))), .008 * noise.noise(Vector((0., seed, 1.))), 1. + .020 * noise.noise(Vector((seed, 3., 3.)))
        closed = 1. if k % 2 else -1.                            # the side on which this layer is folded
        mesh = bmesh.new()
        uv = mesh.loops.layers.uv.new("UVMap")
        rows = []
        # Round it goes: over the top, round the fold, back below; open at the other side.
        for j in range(nv + 1):
            t = j / nv
            row = []
            for i in range(nu + 1):
                q = spread[i]
                x = width * grow * (q - .5)
                # Towards its ends the layer is thinner and wavy.
                end = max(0., 1. - min(q, 1. - q) / .10)
                half = each * .46 * (1. - .22 * end ** 2) * math.sqrt(1. - .93 * max(0., 1. - min(q, 1. - q) * width / .011) ** 2) * (1. + .22 * noise.noise(Vector((x * 9., seed, 2.))))
                run = deep * (1. + .012 * noise.noise(Vector((x * 7., seed, 5.))))
                if t < .40: y, z = run * (t / .40 - .5), half
                elif t <= .60:
                    a = math.pi * (t - .40) / .20
                    y, z = run * .5 + half * 1.25 * math.sin(a), half * math.cos(a)
                else: y, z = run * (.5 - (t - .60) / .40), -half
                y *= closed
                mid = top + each * .5
                wave = .0032 * noise.noise(Vector((x * 8., y * 8., seed * .35))) + .0014 * noise.noise(Vector((x * 24., y * 24., seed)))
                wave -= .0060 * (k / count) * (2. * abs(y) / deep) ** 4 + .0050 * (k / count) * (2. * abs(q - .5)) ** 6
                x += .004 * noise.noise(Vector((y * 10., seed, z * 60.))) * end
                row.append((mesh.verts.new((x + dx, y + dy, max(.0004, mid + z + wave * (k + .6) / count))), (q * width + .13 * k, t * deep * 2.2 + .21 * k)))
            rows.append(row)
        for a, b in zip(rows, rows[1:]):
            for i in range(nu):
                made = mesh.faces.new([c[0] for c in (a[i], b[i], b[i + 1], a[i + 1])][::int(closed)])
                for loop, c in zip(made.loops, (a[i], b[i], b[i + 1], a[i + 1])[::int(closed)]): loop[uv].uv = c[1]
        # Both ends: what is folded inside shows as thinner folds.
        for side in (0, nu):
            for depth in (0,):
                edge = [rows[j][side] for j in range(nv + 1)]
                n = nv // 2
                for j in range(n):
                    quad = (edge[j], edge[j + 1], edge[nv - j - 1], edge[nv - j])
                    if len({c[0] for c in quad}) < 4: quad = (edge[j], edge[j + 1], edge[nv - j])
                    made = mesh.faces.new([c[0] for c in quad][::-1 if (side == 0) == (closed > 0) else 1])
                    for loop, c in zip(made.loops, quad[::-1 if (side == 0) == (closed > 0) else 1]): loop[uv].uv = (c[1][0] + c[0].co.z, c[1][1])
        bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces[:])
        tell(kit._new_object("layer", mesh, CANVAS, "keep", "xz"), lods, wear=False)
        top += each
    return top


def drop_cloth(kit, form):
    use(kit)
    data = s.dress(kit, "Kit_TransDropCloth")
    dice = random.Random("cloth" + form)
    high = {"A": .086, "B": .078}[form]
    # What the last layer falls on: the folded ones, and the floor.
    core = bmesh.new()
    bmesh.ops.create_cube(core, size=1.)
    bmesh.ops.bevel(core, geom=core.edges[:], offset=.0, segments=1)
    wide, deep, top_ = .462, .350, high + .003
    for v in core.verts: v.co = Vector((v.co.x * wide, v.co.y * deep, (v.co.z + .5) * top_))
    bmesh.ops.bevel(core, geom=[e for e in core.edges if min(v.co.z for v in e.verts) > high * .9], offset=.010, segments=3, profile=.5, affect="EDGES")
    ground = bmesh.new()
    bmesh.ops.create_grid(ground, x_segments=1, y_segments=1, size=2.)
    below = [solid("core", core, .003), solid("ground", ground, .003)]
    nu, nv, size = 54, 70, (.50, .64)
    turn = math.radians({"A": 9., "B": -13.}[form])
    seed = dice.uniform(0., 50.)

    def place(u, v):
        """It starts above the heap, pushed together so that it must fold."""
        x, y = size[0] * (u - .5) * .93, size[1] * (v - .5) * .94 - (.150 if form == "A" else .140)
        p = Vector((x * math.cos(turn) - y * math.sin(turn), x * math.sin(turn) + y * math.cos(turn), high + .020))
        p.z += .020 * noise.noise(Vector((x * 7., y * 5., seed))) + .010 * math.sin(x * 46. + 3. * noise.noise(Vector((x * 4., y * 6., seed))))
        return p
    cloth = grid("falling", nu, nv, place)
    points = fall(cloth, 46, bending=1.6)
    for obj in [cloth] + below: bpy.data.objects.remove(obj)
    # It may not reach past what Unity's did.
    low, top = data["boundsMin"], data["boundsMax"]
    for p in points:
        for axis, least, most in ((0, -top[0] + .001, -low[0] - .001), (1, -top[2] + .001, -low[2] - .001)):
            soft = .018
            if p[axis] > most - soft: p[axis] = most - soft * math.exp(-(p[axis] - most + soft) / soft)
            if p[axis] < least + soft: p[axis] = least + soft * math.exp((p[axis] - least - soft) / soft)
        p.z = min(p.z, top[1] - .003)
    places = [(i, j) for j in range(nv + 1) for i in range(nu + 1)]
    number = lambda i, j: j * (nu + 1) + i
    links = [{number(a, b) for a, b in ((i - 1, j), (i + 1, j), (i, j - 1), (i, j + 1)) if 0 <= a <= nu and 0 <= b <= nv} for i, j in places]
    cells = [(number(i, j), number(i + 1, j), number(i + 1, j + 1), number(i, j + 1)) for j in range(nv) for i in range(nu)]

    def both(points):
        """Its two sides, a little thicker than they will be."""
        at = lambda i, j: points[number(i, j)]
        way = [((at(min(i + 1, nu), j) - at(max(i - 1, 0), j)).cross(at(i, min(j + 1, nv)) - at(i, max(j - 1, 0)))).normalized() for i, j in places]
        half = [.0021 if min(i / nu * size[0], (nu - i) / nu * size[0], j / nv * size[1], (nv - j) / nv * size[1]) < .020 else .0012 for i, j in places]
        return [([p + n * h * sign for p, n, h in zip(points, way, half)], cells, list(range(len(points)))) for sign in (1., -1.)]

    def keep(p):
        """On the floor, and out of the folded ones, whose edges are round."""
        p.z, r = max(p.z, .0030), .012
        out = (abs(p.x) - wide / 2. + r, abs(p.y) - deep / 2. + r, p.z - top_ + r)
        way = Vector([max(0., c) for c in out])
        if way.length > 1e-6: gap, way = way.length - r, way.normalized()
        else: gap, way = max(out) - r, Vector([float(c == max(out)) for c in out])
        if gap >= .0035: return
        way *= .0035 - gap
        p.x += math.copysign(way.x, p.x); p.y += math.copysign(way.y, p.y); p.z += way.z
    # Canvas is stiff: it has folds, but no creases smaller than a finger.
    for _ in range(7):
        old = [p.copy() for p in points]
        for k, near in enumerate(links): points[k] = old[k].lerp(sum((old[q] for q in near), Vector()) / len(near), .5 if len(near) > 3 else .2)
    for p in points: keep(p)
    untangle(points, links, both, keep)
    for lv, lods in ((0, "0"), (1, "1")):
        layers(kit, form, lv, lods, dice, high=high - .003 * lv, width=(.445, .438)[lv], deep=(.325, .314)[lv])
        sewn(kit, "top layer", points, nu, nv, size, lv, lods, origin=(seed, .2), step=(1, 3)[lv],
             lifted=lambda p: p.z - (top_ if abs(p.x) < wide / 2. and abs(p.y) < deep / 2. else 0.) > .0075)
    s.fits(kit, data)


def build_TransDropCloth(kit): drop_cloth(kit, "A")
def build_TransDropCloth__B(kit): drop_cloth(kit, "B")
