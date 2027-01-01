"""The guard's jacket on the back of his chair, for the Unreal build only. Unity's is a sheet of cloth over the chair; this is a jacket: two
fronts, a back, two sleeves sewn in, a collar that turns over, a waistband, pocket flaps, the blank patch on the sleeve. It is cut flat, sewn,
hung on the same chair and left to fall (Blender's cloth, the same in every export).

Origin, place, levels and bounds are Unity's (Tools/Blender/frontrooms_kit/assets/jacket_draped.py): the chair's own origin.
"""
import math
import random
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector, noise
from mathutils.bvhtree import BVHTree

import kitlib
import unreal_shapes as s
from unreal_shapes import tell
from unreal_home_cloth import fall, untangle
from unreal_home_wood import turned
from unreal_wear import use, worn

MODELS = {"jacket_draped": ("Kit_JacketDraped", "A")}
SMOOTH_ANGLE = 70.
CLOTH, PATCH = "Prop_FabricUniform", "Prop_FabricNavy"
kitlib.register_slot(CLOTH, (.10, .127, .19), .9)
CHAIR = "Assets/Resources/Props/Models/Kit_TaskChair_Charcoal.fbx"
NX, NY, NS = 26, 30, 28                                 # cells across the chest, up the front, down a sleeve
ARM = 12                                                # rows of the armhole


def mix(a, b, t): return a + (b - a) * t


class Garment:
    """The cut pieces as grids that share their seams. A point knows its place in the flat pattern and where it hangs at first."""

    def __init__(self):
        self.at, self.flat, self.faces, self.names = [], [], [], {}

    def point(self, name, place, flat):
        if name not in self.names:
            self.names[name] = len(self.at)
            self.at.append(Vector(place)); self.flat.append(flat)
        return self.names[name]

    def panel(self, grid, away):
        """grid[j][i] of point numbers; away: which way is outside, for a point of it."""
        score = 0.
        for a, b in zip(grid, grid[1:]):
            for i in range(len(a) - 1):
                p, q, w = self.at[a[i]], self.at[a[i + 1]], self.at[b[i]]
                score += (q - p).cross(w - p).dot(away((p + q + w) / 3.))
        outward = score > 0.
        for a, b in zip(grid, grid[1:]):
            for i in range(len(a) - 1):
                quad = [a[i], a[i + 1], b[i + 1], b[i]]
                if len(set(quad)) < 3: continue
                quad = [q for k, q in enumerate(quad) if q != quad[k - 1]]
                self.faces.append(quad if outward else quad[::-1])


def shoulder(x):
    """The height of the shoulder seam."""
    k = max(0., abs(x) - .082) / .158
    return .966 - .010 * k - .030 * k ** 3


def cut(hand):
    g = Garment()
    half, low, mid = .262, .405, .302
    neck = .082

    def height(x, j, layer):
        """Row j at x: even steps from the hem to the seam, or to the neckline."""
        top = shoulder(x)
        if abs(x) < neck:
            k = abs(x) / neck
            top = .966 - (.014 if layer == "back" else .105) * math.sqrt(max(0., 1. - k * k))
        return mix(low + .012 * noise.noise(Vector((x * 6., 1., 2.))), top, j / NY)

    def depth(x, z, layer, seam):
        """How far it stands off the middle of the chair's back when it is hung up."""
        near = min(1., max(0., (half - abs(x)) / .050))
        down = min(1., max(0., (shoulder(x) - z) / .060))
        bow = math.sqrt(max(0., 1. - (1. - near) ** 2)) * math.sqrt(max(0., 1. - (1. - down) ** 2)) if not seam else 0.
        return mid + (.083 if layer == "back" else -.098) * bow

    grids = {}
    for layer in ("back", "left", "right"):
        cols = range(NX + 1) if layer == "back" else range(NX // 2 + 1)
        rows = []
        for j in range(NY + 1):
            row = []
            for i in cols:
                if layer == "back": x = half * (2. * i / NX - 1.)
                elif layer == "left": x = -half + (half - .016) * i / (NX // 2)
                else: x = .016 + (half - .016) * i / (NX // 2)
                edge = layer == "back" and i in (0, NX) or layer == "left" and i == 0 or layer == "right" and i == NX // 2
                over = j == NY and abs(x) >= neck - .004
                z = height(x, j, "back" if layer == "back" else "front")
                sx = -1 if x < 0 else 1
                # Side seams below the arm and the seams on the shoulder are one for the two sides.
                if edge and j <= NY - ARM: name = ("side", sx, j)
                elif over and layer != "back":
                    k = min(range(NX + 1), key=lambda q: abs(half * (2. * q / NX - 1.) - x))
                    name = ("seam", k)
                elif over: name = ("seam", i)
                else: name = (layer, i, j)
                # A little narrower at the waist, and it hangs askew.
                wide = mix(.955, 1., min(1., (z - low) / .22))
                x3 = x * wide - .012
                row.append(g.point(name, (x3, depth(x, z, "back" if layer == "back" else "front", name[0] in ("side", "seam")), z), (x + (.9 if layer == "back" else 0.), z)))
            rows.append(row)
        grids[layer] = rows
        g.panel(rows, lambda p, layer=layer: Vector((0., 1. if layer == "back" else -1., 0.)))
    # Sleeves: two leaves each, sewn to the armhole; the left one falls beside the chair, the right one slid behind it.
    paths = {-1: (((-.262, mid, .922), (-.322, mid, .880), (-.346, mid, .760), (-.340, mid - .004, .600), (-.330, mid - .010, .425)), ((-.262, mid, None), (-.268, mid, .640), (-.262, mid, .580), (-.246, mid - .004, .510), (-.232, mid - .010, .418))),
             1: (((.262, mid, .922), (.266, .345, .870), (.244, .408, .760), (.214, .415, .610), (.190, .414, .440)), ((.262, mid, None), (.196, .372, .655), (.150, .404, .590), (.118, .414, .515), (.096, .414, .430)))}
    for sx, (upper, lower) in paths.items():
        side = "left" if sx < 0 else "right"
        front_col, back_col = (0 if sx < 0 else NX // 2), (0 if sx < 0 else NX)
        pit = g.at[g.names[("side", sx, NY - ARM)]]
        lower = [(pit.x, pit.y, pit.z)] + list(lower[1:])
        tip = g.at[grids["back"][NY][back_col]]
        upper = [(tip.x, tip.y, tip.z)] + list(upper[1:])
        up, down = (s.curve([Vector(p) for p in line], NS // 4) for line in (upper, lower))
        n = ARM
        for leaf, sign in (("front", -1.), ("back", 1.)):
            hole = [grids[side if leaf == "front" else "back"][NY - ARM + k][front_col if leaf == "front" else back_col] for k in range(ARM + 1)]
            rows = [hole]
            for t in range(1, NS + 1):
                f = t / NS
                row = []
                for k in range(n + 1):
                    q = k / n
                    a = down[t].lerp(up[t], q)
                    along = (up[min(t + 1, NS)] - up[t - 1]).normalized()
                    across = (up[t] - down[t]).normalized()
                    out = along.cross(across).normalized()
                    if out.y > 0.: out = -out
                    puff = .042 * math.sqrt(max(0., 1. - (2. * q - 1.) ** 2)) * mix(1., .62, f) * min(1., f * 6.)
                    name = ("sleeve", sx, "low" if k == 0 else "high" if k == n else (leaf, k), t)
                    row.append(g.point(name, a - out * sign * puff if sign > 0 else a + out * puff, (2. + sx * .3 + (q - .5) * mix(.235, .125, f), .9 - f * .55)))
                rows.append(row)
            grids[(sx, leaf)] = rows
            g.panel(rows, lambda p, up=up, down=down: p - min((a.lerp(b, .5) for a, b in zip(up, down)), key=lambda m: (m - p).length))
    return g, grids


def hang(g):
    """Hangs it on Unity's chair and lets it fall."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(s.library() / CHAIR))
    new = [o for o in bpy.data.objects if o not in before]
    chair = next(o for o in new if o.type == "MESH" and "LOD0" in o.name)
    for o in new:
        if o is not chair: bpy.data.objects.remove(o, do_unlink=True)
    chair.modifiers.new("hit", "COLLISION")
    chair.collision.thickness_outer, chair.collision.cloth_friction, chair.collision.damping = .009, 30., .8
    mesh = bpy.data.meshes.new("garment")
    mesh.from_pydata([tuple(p) for p in g.at], [], g.faces)
    obj = bpy.data.objects.new("garment", mesh)
    bpy.context.scene.collection.objects.link(obj)
    held = [k for name, k in g.names.items() if name[0] == "seam"]
    points = fall(obj, 54, mass=.34, bending=1.8, held=held, quality=8, apart=.0040)
    bpy.data.objects.remove(obj)
    tree = BVHTree.FromPolygons([chair.matrix_world @ v.co for v in chair.data.vertices], [tuple(f.vertices) for f in chair.data.polygons])
    if not SHOW: bpy.data.objects.remove(chair, do_unlink=True)
    return points, tree


def rebuilt_chair():
    """The same chair as this build has it: its back is thicker. None while it has not been exported."""
    path = Path(__file__).resolve().parents[2] / "Migration/Unreal/SourceArt" / CHAIR
    if not path.exists(): return None
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(path))
    new = [o for o in bpy.data.objects if o not in before]
    chair = next(o for o in new if o.type == "MESH" and "LOD0" in o.name)
    tree = BVHTree.FromPolygons([chair.matrix_world @ v.co for v in chair.data.vertices], [tuple(f.vertices) for f in chair.data.polygons])
    for o in new: bpy.data.objects.remove(o, do_unlink=True)
    return tree


def clear(g, points, links, chair):
    """Nothing of the chair may come through: the chair of this build is not to the millimetre the one it was hung on."""
    near = [(x, z) for x in (-.016, 0., .016) for z in (-.016, 0., .016)]

    def first(p, way):
        hits = [chair.ray_cast(Vector((p.x + x, .30 + way * .7, p.z + z)), Vector((0., -way, 0.)))[0] for x, z in near]
        return [h.y for h in hits if h]
    for name, k in g.names.items():
        p = points[k]
        if (name[0] == "back" or name[0] == "sleeve" and name[1] > 0) and abs(p.x) < .25:
            ys = [y for y in first(p, 1.) if y > .18]
            if ys: p.y = max(p.y, max(ys) + .012 + (.007 if name[0] == "sleeve" else 0.))
        if name[0] in ("left", "right") and p.z > .62 and abs(p.x) < .24:
            hits = [chair.ray_cast(Vector((p.x + x, .13, p.z + z)), Vector((0., 1., 0.)))[0] for x, z in near]
            ys = [h.y for h in hits if h and .19 < h.y < .32]
            if ys: p.y = min(p.y, min(ys) - .009)
        if p.z > .85 and name[0] == "seam":
            tops = [chair.ray_cast(Vector((p.x + x, p.y + z, 1.2)), Vector((0., 0., -1.)))[0] for x, z in near]
            zs = [h.z for h in tops if h and h.z > .84]
            if zs and p.z < max(zs) + .007: p.z = min(.966, max(zs) + .008)
    # Over the top of the chair it lies close: the row below the seam goes over the edge first and then down.
    for name, k in list(g.names.items()):
        if name[0] not in ("back", "left", "right") or name[2] != NY - 1: continue
        ups = [q for q in links[k] if points[q].z > points[k].z and (g.flat[q][1] - g.flat[k][1]) > .004]
        down = g.names.get((name[0], name[1], NY - 2))
        if not ups or down is None: continue
        seam = points[ups[0]]
        if abs(seam.x + .012) < .088: continue
        points[k].z = max(points[k].z, seam.z - .005)
        points[k].y = points[down].y + (-.002 if name[0] == "back" else .002)
    # Where it was pushed away the cloth goes over in a slope, not in a step.
    pushed = [p.copy() for p in points]
    for step in range(26):
        old = [p.copy() for p in points]
        for name, k in g.names.items():
            if step > 5 and name[0] != "back" or name[0] not in ("back", "left", "right") or len(links[k]) < 4: continue
            y = sum(old[q].y for q in links[k]) / len(links[k])
            points[k].y = max(pushed[k].y, old[k].y * .4 + y * .6) if name[0] == "back" else min(pushed[k].y, old[k].y * .4 + y * .6)


SHOW = False                                            # leaves the chair in the scene, to look at it


def jacket(kit):
    use(kit)
    data = s.json.loads((s.library() / "Assets/Resources/Props/Models/Kit_JacketDraped.json").read_text(encoding="utf-8"))
    hand = random.Random("jacket")
    g, grids = cut(hand)
    points, chair = hang(g)
    low, top = data["boundsMin"], data["boundsMax"]
    for p in points:
        for axis, least, most in ((0, -top[0] + .003, -low[0] - .003), (1, -top[2] + .003, -low[2] - .003), (2, low[1] + .003, top[1] - .018)):
            soft = .014
            if p[axis] > most - soft: p[axis] = most - soft * math.exp(-(p[axis] - most + soft) / soft)
            if p[axis] < least + soft: p[axis] = least + soft * math.exp((p[axis] - least - soft) / soft)
    for side, cols in (("left", range(NX // 2, NX // 2 - 3, -1)), ("right", range(0, 3))):
        for depth, i in enumerate(cols):
            ids = [row[i] for row in grids[side]]
            for _ in range(14 - 5 * depth):
                line = [points[k].copy() for k in ids]
                for j in range(1, len(ids) - 1): points[ids[j]] = line[j].lerp((line[j - 1] + line[j + 1]) / 2., .6)
    for side in ("back", "left", "right"):
        for depth in (0, 1):
            ids = grids[side][depth]
            for _ in range(10 - 4 * depth):
                line = [points[k].copy() for k in ids]
                for i in range(1, len(ids) - 1): points[ids[i]] = line[i].lerp((line[i - 1] + line[i + 1]) / 2., .5)
    for side, way in (("left", 1), ("right", -1)):
        rows = grids[side]
        cells = NX // 2
        for row in rows:
            col = lambda k: row[cells - k] if way > 0 else row[k]         # 0 at the free edge
            for k in (2, 1, 0):
                a, b = points[col(k + 1)], points[col(k + 3)]
                points[col(k)] = points[col(k)].lerp(a + (a - b).normalized() * (.262 - .016) / cells, .85)
        for k in (0, 1, 2, 3):
            ids = [row[cells - k] if way > 0 else row[k] for row in rows]
            for _ in range(12):
                line = [points[q].copy() for q in ids]
                for j in range(1, len(ids) - 1): points[ids[j]] = line[j].lerp((line[j - 1] + line[j + 1]) / 2., .6)
    links = [set() for _ in points]
    for f in g.faces:
        for a, b in zip(f, f[1:] + f[:1]): links[a].add(b); links[b].add(a)
    for _ in range(2):
        old = [p.copy() for p in points]
        for k, near_ in enumerate(links):
            if len(near_) > 3: points[k] = old[k].lerp(sum((old[q] for q in near_), Vector()) / len(near_), .35)
    # What the iron of the chair kneaded into the back, the weight of the cloth pulls flat again.
    for _ in range(16):
        old = [p.copy() for p in points]
        for name, k in g.names.items():
            if name[0] == "back" and name[2] < NY * .62 and len(links[k]) > 3: points[k] = old[k].lerp(sum((old[q] for q in links[k]), Vector()) / len(links[k]), .5)
    clear(g, points, links, chair)
    # The corners of the neckline were thrown into a heap by the fall: they hang over like a lapel, without creases.
    top_rows = {k: max(0., 1. - (NY - name[2]) / 11.) * max(0., 1. - (name[1] if name[0] == "right" else NX // 2 - name[1]) / 8.) for name, k in g.names.items() if name[0] in ("left", "right")}
    for _ in range(26):
        old = [p.copy() for p in points]
        for k, share in top_rows.items():
            if share > 0.: points[k] = old[k].lerp(sum((old[q] for q in links[k]), Vector()) / len(links[k]), .75 * share ** .5)
    # All of it cut along the same diagonals, or one sheet would show through the other.
    threes = [three for f in g.faces for three in ((f,) if len(f) == 3 else ((f[0], f[1], f[2]), (f[0], f[2], f[3])))]

    def both(points):
        way = [Vector() for _ in points]
        for a, b, c in threes:
            n = (points[b] - points[a]).cross(points[c] - points[a])
            for k in (a, b, c): way[k] += n
        return [([p + n.normalized() * h for p, n in zip(points, way)], threes, list(range(len(points)))) for h in (.0040, -.0032)]

    chairs = [tree for tree in (chair, rebuilt_chair()) if tree]

    def off(p, least=.0085):
        """Clear of the chair it hangs on."""
        for tree in chairs:
            at, n, _, far = tree.find_nearest(p, .04)
            if at is None: continue
            gap = math.copysign(far, (p - at).dot(n))
            if gap >= least: continue
            way = (p - at).normalized() if gap > 1e-5 else n
            p.x, p.y, p.z = p + way * (least - gap)
    # The neckline carries the collar, which needs room of its own over the top of the backrest.
    nape = [k for name, k in g.names.items() if name[0] in ("back", "left", "right", "seam") and points[k].z > .84 and abs(points[k].x + .012) < .125]
    spans = [(k, q) for k in nape for q in links[k] if k < q and q in set(nape)]
    for turn in range(14):
        for p in points: off(p)
        if turn < 6:
            old = [p.copy() for p in points]
            for k in nape: points[k] = old[k].lerp(sum((old[q] for q in links[k]), Vector()) / len(links[k]), .35)
        # Not only its points: no edge may cut through the top of the backrest either.
        for k, q in spans:
            for share in (.25, .5, .75):
                was = points[k].lerp(points[q], share)
                now = was.copy(); off(now, .0130)
                push = (now - was) * 1.1
                points[k] += push * (1. - share); points[q] += push * share
    untangle(points, links, both, off)
    # Its two sides: the cloth, and the lining a few millimetres behind it where one can look in.
    shell = bmesh.new()
    torso = {k for name, k in g.names.items() if name[0] != "sleeve" or name[3] <= 10}         # and as far as one can look into a sleeve
    verts = [shell.verts.new(p) for p in points]
    for f in g.faces: shell.faces.new([verts[k] for k in f])
    shell.normal_update()
    normals = [v.normal.copy() for v in verts]
    shell.verts.index_update()
    opened = [e for e in shell.edges if len(e.link_faces) == 1]
    edge_verts = {v.index for e in opened for v in e.verts}
    near, ring = {k: 0 for k in edge_verts}, set(edge_verts)
    for step in range(1, 6):
        grown = {w.index for k in ring for e in verts[k].link_edges for w in e.verts if w.index not in near}
        for k in grown: near[k] = step
        ring = grown
    thick = [.0016 + (.0012 if near.get(k, 9) <= 1 else 0.) for k in range(len(points))]
    uv = lambda k: g.flat[k]
    cloth = bmesh.new()
    layer = cloth.loops.layers.uv.new("UVMap")
    outer = [cloth.verts.new(points[k] + normals[k] * thick[k]) for k in range(len(points))]
    inner = {k: cloth.verts.new(points[k] - normals[k] * thick[k]) for k in edge_verts}

    lining = bmesh.new()
    other = lining.loops.layers.uv.new("UVMap")
    # Away from the edges the lining hangs free of the cloth, so that it stays behind it when a level farther away is made with fewer faces.
    inside = {k: lining.verts.new(points[k] - normals[k] * (thick[k] + .0012 * min(4, max(0, near.get(k, 9) - 1)))) for k in set(near) | torso}

    # The waistband and the cuffs are a second layer of the same faces; the cloth ends under them.
    torso_rows = lambda n: {k for key in ("back", "left", "right") for row in grids[key][:n] for k in row}
    arm_rows = lambda sx, n: {k for leaf in ("front", "back") for row in grids[(sx, leaf)][NS + 1 - n:] for k in row}
    bands = [("waistband", torso_rows(4), torso_rows(3), .0027, CLOTH)] + [("cuff", arm_rows(sx, 4), arm_rows(sx, 3), .0025, CLOTH) for sx in (-1, 1)]
    # The blank patch on the sleeve that shows, across its upper seam.
    badge = lambda t0, t1, k0: {row[k] for leaf in ("front", "back") for row in grids[(-1, leaf)][t0:t1 + 1] for k in range(k0, ARM + 1)}
    bands.append(("shoulder patch", badge(3, 7, ARM - 2), badge(4, 6, ARM - 1), .0020, worn(PATCH)))
    covered = lambda ids: any(under.issuperset(ids) for _, _, under, _, _ in bands)

    def face(ids, vs):
        made = cloth.faces.new(vs)
        for loop, k in zip(made.loops, ids): loop[layer].uv = uv(k)
    for three in threes:
        if not covered(three): face(three, [outer[k] for k in three])
        if all(k in inside for k in three):
            made = lining.faces.new([inside[k] for k in three[::-1]])
            for loop, k in zip(made.loops, three[::-1]): loop[other].uv = uv(k)
    hem = set()
    for e in opened:
        f = e.link_faces[0]
        loop = next(l for l in f.loops if l.edge == e)
        a, b = loop.vert.index, loop.link_loop_next.vert.index
        hem.add(frozenset((a, b)))
        if not any({a, b} <= whole for _, whole, _, _, _ in bands): face([b, a, a, b], [outer[b], outer[a], inner[a], inner[b]])
    shell.free()
    for v in [v for v in cloth.verts if not v.link_faces]: cloth.verts.remove(v)
    for v in [v for v in lining.verts if not v.link_faces]: lining.verts.remove(v)
    jacket_ = tell(kit._new_object("jacket", cloth, CLOTH, "keep", "xz"), "0", wear=False)
    tell(kit._new_object("lining", lining, worn(PATCH), "keep", "xz"), "0", wear=False)
    for name, whole, _, lift, slot in bands:
        mesh = bmesh.new()
        uvs = mesh.loops.layers.uv.new("UVMap")
        mine, sides = [three for three in threes if whole.issuperset(three)], {}
        for three in mine:
            for a, b in zip(three, three[1:] + three[:1]): sides.setdefault(frozenset((a, b)), []).append((a, b))
        rim = [found[0] for found in sides.values() if len(found) == 1]
        ends = {k for a, b in rim if frozenset((a, b)) not in hem for k in (a, b)}
        over = {k: mesh.verts.new(points[k] + normals[k] * (thick[k] + lift * (.5 if k in ends else 1.))) for k in sorted({k for three in mine for k in three})}
        low_ = {}
        def put_(ids, vs):
            made = mesh.faces.new(vs)
            for loop, k in zip(made.loops, ids): loop[uvs].uv = (uv(k)[0] + .37, uv(k)[1] + .21)
        for three in mine: put_(three, [over[k] for k in three])
        for a, b in rim:
            at_hem = frozenset((a, b)) in hem
            for k in (a, b):
                if (k, at_hem) not in low_: low_[(k, at_hem)] = mesh.verts.new(points[k] + normals[k] * (-thick[k] if at_hem else thick[k] - .0005))
            put_([b, a, a, b], [over[b], over[a], low_[(a, at_hem)], low_[(b, at_hem)]])
        tell(kit._new_object(name, mesh, slot, "keep", "xz"), "0", wear=False)

    def on(grid, u, v, lift=0.):
        """A point on a piece: u across its columns, v up its rows (0 to 1), lifted off the cloth."""
        rows, cols = len(grid) - 1, len(grid[0]) - 1
        x, y = min(max(u, 0.), 1.) * cols, min(max(v, 0.), 1.) * rows
        i, j = min(int(x), cols - 1), min(int(y), rows - 1)
        fx, fy = x - i, y - j
        ids = (grid[j][i], grid[j][i + 1], grid[j + 1][i], grid[j + 1][i + 1])
        w = ((1. - fx) * (1. - fy), fx * (1. - fy), (1. - fx) * fy, fx * fy)
        p, n = (sum((q[k] * a for k, a in zip(ids, w)), Vector()) for q in (points, normals))
        return p + n.normalized() * lift

    def heap(objs):
        """What lies there already."""
        corners, faces = [], []
        for obj in objs:
            base = len(corners)
            corners += [v.co.copy() for v in obj.data.vertices]
            faces += [tuple(base + i for i in f.vertices) for f in obj.data.polygons]
        return BVHTree.FromPolygons(corners, faces)

    def high(tree, p, n, wide=.009):
        """How far what lies there stands above p, the highest spot within reach; and right at p."""
        a = n.orthogonal().normalized(); b = n.cross(a)
        found = []
        for x, y in ((0., 0.), (1., 0.), (-1., 0.), (0., 1.), (0., -1.), (.7, .7), (-.7, .7), (.7, -.7), (-.7, -.7)):
            hit = tree.ray_cast(p + n * .025 + (a * x + b * y) * wide, -n, .050)[0]
            found.append((hit - p).dot(n) if hit else None)
        seen = [h for h in found if h is not None] or [.0028]
        return max(seen), found[0] if found[0] is not None else min(seen)

    def sewn_on(name, slot, grid, box, outline, lift, under, nu=8, nv=8):
        """A patch or a flap: a second piece of cloth on top of what is there, its edge turned in."""
        u0, v0, u1, v1 = box
        mesh, tree = bmesh.new(), heap(under)
        uvs = mesh.loops.layers.uv.new("UVMap")
        spots = {}
        for j in range(nv + 1):
            for i in range(nu + 1):
                a, b = outline(i / nu, j / nv)
                u, v = mix(u0, u1, a), mix(v0, v1, b)
                p = on(grid, u, v)
                n = (on(grid, u, v, 1.) - p).normalized()
                top_, here = high(tree, p, n)
                edge_ = i in (0, nu) or j in (0, nv)
                spots[(i, j)] = (mesh.verts.new(p + n * (top_ + lift * (.55 if edge_ else 1.))), mesh.verts.new(p + n * (here - .0010)) if edge_ else None, (a * .09 + .4, b * .09 + .3))

        def made_of(keys, which):
            f = mesh.faces.new([spots[k][w] for k, w in zip(keys, which)])
            for loop, k in zip(f.loops, keys): loop[uvs].uv = spots[k][2]
        for j in range(nv):
            for i in range(nu): made_of(((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)), (0, 0, 0, 0))
        rim = [(i, 0) for i in range(nu)] + [(nu, j) for j in range(nv)] + [(i, nv) for i in range(nu, 0, -1)] + [(0, j) for j in range(nv, 0, -1)]
        for a, b in zip(rim, rim[1:] + rim[:1]): made_of((b, a, a, b), (0, 0, 1, 1))
        mesh.normal_update()
        want = on(grid, (u0 + u1) / 2., (v0 + v1) / 2., 1.) - on(grid, (u0 + u1) / 2., (v0 + v1) / 2., 0.)
        bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces[:])
        mesh.normal_update()
        if sum(f.normal.dot(want) * f.calc_area() for f in mesh.faces) < 0.: bmesh.ops.reverse_faces(mesh, faces=mesh.faces[:])
        return tell(kit._new_object(name, mesh, slot, "keep", "xz"), "0", wear=False)

    plain = lambda a, b: (a, b)
    # Pocket flaps with a point, on both fronts; a button on each.
    flap = lambda a, b: (a, mix(.22 * (1. - abs(2. * a - 1.)) * -1. + .22, 1., b))
    for side, u0, u1 in (("left", .05, .45), ("right", .30, .74)):
        pocket = sewn_on("pocket", CLOTH, grids[side], (u0 + .02, .40, u1 - .02, .60), plain, .0016, [jacket_], nu=7, nv=7)
        lid = sewn_on("pocket flap", CLOTH, grids[side], (u0, .585, u1, .665), flap, .0016, [jacket_, pocket])
        p = on(grids[side], (u0 + u1) / 2., .608)
        n = (on(grids[side], (u0 + u1) / 2., .608, 1.) - p).normalized()
        p += n * (high(heap([lid]), p, n, .003)[0] - .0003)
        turned(kit, "button", "Prop_PlasticBlack", [(.0058, 0.), (.0060, .0008), (.0050, .0016), (.0036, .0012), (.0002, .0012)], Matrix.Translation(p) @ n.to_track_quat("Z", "Y").to_matrix().to_4x4(), 14, "0", wear=False, caps=(False, False))
    collar(kit, points, normals, thick, grids, off, top[1] - .0015)
    for key in ("lodDistances", "budget", "station"):
        if key in data: kit.meta[key] = data[key]
    kit.no_collider()
    kit.tag(*data["tags"])
    s.fits(kit, data)


def collar(kit, points, normals, thick, grids, off, limit):
    """Knitted like the waistband: a band that holds the edge of the neckline between its two sides and stands two fingers high."""
    line = []
    for key, cols in (("left", range(NX // 2, -1, -1)), ("back", range(NX + 1)), ("right", range(NX // 2 + 1))):
        row, under = grids[key][NY], grids[key][NY - 1]
        for i in cols:
            x = {"left": -.262 + .246 * i / (NX // 2), "back": .262 * (2. * i / NX - 1.), "right": .016 + .246 * i / (NX // 2)}[key]
            if abs(x) > .084 or line and line[-1][0] == row[i]: continue
            line.append((row[i], under[i]))
    last = len(line) - 1
    place = [points[k].copy() for k, _ in line]
    out = [normals[k].copy() for k, _ in line]
    into = [(points[q] - points[k]).normalized() for k, q in line]
    up = [(-w * .75 + Vector((0., 0., .55))).normalized() for w in into]
    for _ in range(7):
        for list_ in (out, up, into):
            old = [v.copy() for v in list_]
            for k in range(1, last): list_[k] = (old[k] * .4 + (old[k - 1] + old[k + 1]) * .3).normalized()
    for _ in range(2):
        old = [v.copy() for v in place]
        for k in range(1, last): place[k] = old[k].lerp((old[k - 1] + old[k + 1]) / 2., .5)
    # Close stations, so that it goes round the top of the backrest and not through it.
    fine = lambda list_: [list_[k].lerp(list_[k + 1], share / 3.) for k in range(last) for share in range(3)] + [list_[last]]
    thin = [thick[k] for k, _ in line]
    thin = [mix(thin[k], thin[k + 1], share / 3.) for k in range(last) for share in range(3)] + [thin[last]]
    place, out, up, into = fine(place), fine(out), fine(up), fine(into)
    last = len(place) - 1
    for p in place: off(p, .0115)
    mesh = bmesh.new()
    uv = mesh.loops.layers.uv.new("UVMap")
    rows, far = [], 0.
    for k, (p, n, u, w) in enumerate(zip(place, out, up, into)):
        if k: far += (p - place[k - 1]).length
        end = min(k, last - k) / last
        h, t = mix(.017, .027, min(1., end / .25)), thin[k]
        h = min(h, max(.006, (limit - p.z) / max(.3, u.z)))           # over the backrest it may stand no higher than Unity's jacket
        side = (u.cross(n)).normalized(); n2 = side.cross(u).normalized()
        if n2.dot(n) < 0.: n2 = -n2
        ring = [p + w * .0075 + n * (t - .0008), p + w * .0070 + n * (t + .0030), p + n * (t + .0034), p + u * h * .5 + n2 * .0046, p + u * (h - .0016) + n2 * .0032, p + u * h + n2 * .0008,
                p + u * (h - .0016) - n2 * .0018, p + u * h * .5 - n2 * .0030, p - n * (t + .0020), p + w * .0070 - n * (t + .0016), p + w * .0075 - n * (t - .0008)]
        for q in ring:
            off(q, .0016)
            q.z = min(q.z, limit)
        rows.append([(mesh.verts.new(q), (3.2 + far, .2 + .006 * i)) for i, q in enumerate(ring)])

    def face(corners):
        made = mesh.faces.new([c[0] for c in corners])
        for loop, c in zip(made.loops, corners): loop[uv].uv = c[1]
    for a, b in zip(rows, rows[1:]):
        for i in range(len(a) - 1): face((a[i], b[i], b[i + 1], a[i + 1]))
    for row in (rows[0], rows[-1]):
        for i in range(1, 5): face((row[i], row[i + 1], row[9 - i], row[10 - i]) if i < 4 else (row[4], row[5], row[6]))
    bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces[:])
    mesh.normal_update()
    mesh.faces.ensure_lookup_table()
    if sum(mesh.faces[k * 10 + 2].normal.dot(out[k]) for k in range(last)) < 0.: bmesh.ops.reverse_faces(mesh, faces=mesh.faces[:])
    return tell(kit._new_object("collar", mesh, CLOTH, "keep", "xz"), "0", wear=False)


def build_JacketDraped(kit): jacket(kit)
