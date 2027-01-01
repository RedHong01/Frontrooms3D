"""What a used thing has to know about itself, for the Unreal build only.

Every part of a model gets two more UV channels beside its metres, and FrontRoomsPropUse.h reads them:

  Wear   metres from the nearest edge that sticks out, metres from the nearest inner corner; REACH where neither is near
  Part   a number of the part's own between 0 and 1, and what people do with it (the numbers below)

A flat face has no points near its edges, so each gets a narrow frame inside its border: across that frame the distance grows evenly, and
the picture is exact however large the face is. Unreal counts the second number of a pair from the other side; that is undone here.

use(kit) before the parts are joined; worn(slot) is the finish that reads the channels.
"""
import math
import zlib

import bmesh

import kitlib

REACH = .007                                            # metres: nothing wears farther from an edge than this
PLAIN, TOUCHED, VENT, KEY, LABEL, NOTE, TAG, PRINTED, GREY_KEY, PAGE, EDGES, FOLDER, CARD = range(13)
STANDS = .25                                            # added to the kind on what stands on the floor and is higher than a desk
# Finishes that have a used version, with the look they have in Blender.
WORN = {"Prop_PlasticBeige": ((.66, .60, .47), .5), "Prop_PlasticGrey": ((.12, .12, .11), .5), "Prop_PlasticBlack": ((.02, .02, .02), .5),
        "Prop_PlasticWhite": ((.72, .68, .58), .5), "Prop_PlasticPutty": ((.54, .48, .35), .5), "Prop_SteelPutty": ((.45, .39, .28), .5),
        "Prop_SteelBlack": ((.03, .03, .03), .5), "Prop_LaminateBeige": ((.47, .37, .22), .5), "Prop_PVCEdge": ((.02, .01, .01), .5),
        "Prop_SteelBrown": ((.10, .06, .04), .5), "Prop_SteelAlmond": ((.55, .48, .35), .5), "Prop_SteelBeige": ((.50, .44, .32), .5),
        "Prop_FabricCubicle": ((.05, .09, .14), .9), "Prop_FabricTeal": ((.03, .12, .12), .9), "Prop_FabricNavy": ((.02, .03, .08), .9), "Prop_FabricCharcoal": ((.05, .05, .05), .9),
        "Prop_FabricBeige": ((.45, .38, .26), .9), "Prop_FabricChair": ((.04, .05, .07), .9), "Prop_WoodOak": ((.38, .22, .10), .5), "Prop_WoodWalnut": ((.14, .07, .03), .5),
        "Prop_WoodDark": ((.07, .04, .02), .5), "Prop_WoodCherry": ((.22, .08, .04), .5), "Prop_WoodTeak": ((.25, .13, .05), .5), "Prop_WoodEbony": ((.03, .02, .02), .5),
        "Prop_FabricFloral": ((.42, .38, .28), .9), "Prop_VelvetPink": ((.30, .14, .12), .9), "Prop_Plywood": ((.48, .34, .20), .7), "Prop_PinePallet": ((.45, .32, .18), .7)}


def worn(slot):
    """The used version of a finish."""
    name = slot + "_Worn"
    kitlib.register_slot(name, *WORN[slot])
    return name


GRAIN_ON_V = ("Prop_WoodWalnut",)                       # in the pictures of all other woods the grain runs along U


def along(part, finish):
    """Turns a wooden part's picture so that the grain runs the long way of its boards."""
    if not finish.startswith(("Prop_Wood", "Prop_Ply", "Prop_Pine")): return
    mesh, uv = part.data, part.data.uv_layers[0].data
    runs = [0., 0.]
    for face in mesh.polygons:
        loops = list(face.loop_indices)
        sides = [(a, b, (mesh.vertices[mesh.loops[a].vertex_index].co - mesh.vertices[mesh.loops[b].vertex_index].co).length) for a, b in zip(loops, loops[1:] + loops[:1])]
        longest, shortest = max(sides, key=lambda side: side[2]), min(side[2] for side in sides)
        if longest[2] < 2. * shortest: continue
        du, dv = (abs(uv[longest[0]].uv[i] - uv[longest[1]].uv[i]) for i in (0, 1))
        runs[dv > du] += face.area
    wanted = finish in GRAIN_ON_V
    if runs[1 - wanted] > 1.5 * runs[wanted]:
        for point in uv: point.uv = (point.uv[1], point.uv[0])


def own(name, index):
    """The same number for the same part in every export."""
    return (zlib.crc32(f"{name} {index}".encode()) & 1023) / 1024.


def shrunk(points, by):
    """A closed outline (against the clock), moved into itself. Edges shorter than the move allows vanish: where the round of a corner is
    tighter than that, all its points come to one. Returns where each point goes."""
    n = len(points)
    ways = []
    for i in range(n):
        (ax, ay), (bx, by_) = points[i], points[(i + 1) % n]
        size = math.hypot(bx - ax, by_ - ay)
        ways.append(((bx - ax) / size, (by_ - ay) / size) if size > 1e-7 else None)
    alive = [i for i in range(n) if ways[i]]

    def meet(i, j):
        """Where the moved edges i and j cross; j comes after i."""
        (dx, dy), (ex, ey) = ways[i], ways[j]
        px, py = points[i][0] - dy * by, points[i][1] + dx * by
        qx, qy = points[j][0] - ey * by, points[j][1] + ex * by
        across = dx * ey - dy * ex
        if abs(across) < .02: return (qx, qy)
        k = ((qx - px) * ey - (qy - py) * ex) / across
        return (px + dx * k, py + dy * k)
    while len(alive) > 3:
        left = []
        for q, i in enumerate(alive):
            a, b = meet(alive[q - 1], i), meet(i, alive[(q + 1) % len(alive)])
            left.append((b[0] - a[0]) * ways[i][0] + (b[1] - a[1]) * ways[i][1])
        least = min(range(len(alive)), key=lambda q: left[q])
        if left[least] > 1e-6: break
        del alive[least]
    out = []
    for i in range(n):
        before = max((k for k in alive if k < i), default=alive[-1])
        after = min((k for k in alive if k >= i), default=alive[0])
        out.append(meet(before, after))
    return out


def rounded(mesh, region, border, step, bend, out):
    """Where the corners of a region are rounder than its frame is wide an inset folds over, and two layers lie in one plane. Such a region
    gets its faces anew, from an outline that was moved in properly. False: nothing was done, the inset will do."""
    edges, after = {e for e, _ in border}, {}
    for f in region:
        for loop in f.loops:
            if loop.edge not in edges: continue
            if loop.vert in after: return False                         # the outline touches itself
            after[loop.vert] = loop.link_loop_next.vert
    first = next(iter(after))
    line, v = [first], after[first]
    while v is not first:
        if v not in after or len(line) > len(after): return False
        line.append(v); v = after[v]
    if len(line) != len(after) or len(line) < 4: return False           # it has holes
    o, normal = line[0].co.copy(), region[0].normal.copy()
    a = (line[1].co - o).normalized(); b = normal.cross(a).normalized()
    at = lambda co: ((co - o).dot(a), (co - o).dot(b))
    flat = [at(v.co) for v in line]
    inner = [(round(x, 7), round(y, 7)) for x, y in shrunk(flat, step)]
    if len(set(inner)) == len(line): return False
    turned = lambda *ps: sum(p[0] * q[1] - q[0] * p[1] for p, q in zip(ps, ps[1:] + ps[:1])) / 2.
    left = [p for k, p in enumerate(inner) if p != inner[k - 1]]
    if len(left) < 3 or len(set(left)) != len(left) or turned(*left) <= 0.: return False
    n = len(line)
    if any(turned(flat[k], flat[(k + 1) % n], inner[(k + 1) % n], inner[k]) < -1e-10 for k in range(n)): return False
    # The finish lies flat on it, so three of its corners tell where the picture is at every other place.
    uv, material, smooth = mesh.loops.layers.uv[0], region[0].material_index, region[0].smooth
    if any(f.material_index != material for f in region): return False
    known = [(at(loop.vert.co), loop[uv].uv.copy()) for f in region for loop in f.loops]
    p0, t0 = known[0]
    p1, t1 = max(known, key=lambda k: math.dist(k[0], p0))
    across = lambda p: (p1[0] - p0[0]) * (p[1] - p0[1]) - (p1[1] - p0[1]) * (p[0] - p0[0])
    p2, t2 = max(known, key=lambda k: abs(across(k[0])))
    whole = across(p2)
    if abs(whole) < 1e-9: return False

    def picture(p):
        k = across(p) / whole
        x, y = p[0] - p0[0] - k * (p2[0] - p0[0]), p[1] - p0[1] - k * (p2[1] - p0[1])
        h = (x * (p1[0] - p0[0]) + y * (p1[1] - p0[1])) / ((p1[0] - p0[0]) ** 2 + (p1[1] - p0[1]) ** 2)
        return t0 + (t1 - t0) * h + (t2 - t0) * k
    if any((picture(p) - t).length > 3e-4 for p, t in known): return False
    bmesh.ops.delete(mesh, geom=region, context="FACES_KEEP_BOUNDARY")
    spots = {p: mesh.verts.new(o + a * p[0] + b * p[1]) for p in left}

    def made(corners, turn=0.):
        face = mesh.faces.new(corners)
        face.material_index, face.smooth = material, smooth
        face.normal_update()
        for loop in face.loops:
            loop[uv].uv = picture(at(loop.vert.co))
            here = 0. if loop.vert in after else REACH
            out[loop] = (here, REACH) if turn > 6. else (REACH, here) if turn < -6. else (REACH, REACH)
    for k in range(n):
        j, p, q = (k + 1) % n, inner[k], inner[(k + 1) % n]
        made([line[k], line[j], spots[p]] if p == q else [line[k], line[j], spots[q], spots[p]], bend.get(frozenset((line[k].index, line[j].index)), 0.))
    made([spots[p] for p in left])
    return True


def frame(mesh, reach=REACH):
    """Gives every flat region of a bmesh its frame. Returns {loop: (outer, inner)} for all loops."""
    mesh.normal_update()
    out, seen, flat = {}, set(), []
    # Faces that came with their frame (Body.fill).
    ring, near = mesh.faces.layers.int.get("fr_ring"), mesh.verts.layers.float.get("fr_near")
    for face in mesh.faces if ring else ():
        if not face[ring]: continue
        seen.add(face)
        for loop in face.loops: out[loop] = (REACH * loop.vert[near] if face[ring] == 1 else REACH, REACH)
    for face in mesh.faces:
        if face in seen: continue
        seen.add(face)
        region, stack = [], [face]
        while stack:
            f = stack.pop()
            region.append(f)
            for edge in f.edges:
                if len(edge.link_faces) != 2: continue
                for g in edge.link_faces:
                    if g not in seen and g.normal.angle(f.normal, 0.) < .012:
                        seen.add(g)
                        stack.append(g)
        flat.append(region)
    for region in flat:
        inside = set(region)
        area = sum(f.calc_area() for f in region)
        border = [(e, [g for g in e.link_faces if g not in inside]) for f in region for e in f.edges if sum(g in inside for g in e.link_faces) == 1]
        around = sum(e.calc_length() for e, _ in border)
        width = 2. * area / max(around, 1e-9)
        bend = {}
        for edge, others in border:
            turn = 0.
            if others:
                f = next(g for g in edge.link_faces if g in inside)
                turn = math.degrees(edge.calc_face_angle_signed(0.))
                if others[0].normal.dot(f.normal) > .99999: turn = 0.
            bend[frozenset(v.index for v in edge.verts)] = turn
        small = area < 1.4e-4 or width < .0022
        if small:
            # A round or a chamfer is the edge itself; a speck of a face is as worn as its rim.
            turns = [t for t in bend.values() if abs(t) > 6.]
            pair = (REACH, REACH) if not turns else (.0004, REACH) if sum(turns) > 0. else (REACH, .0004)
            for f in region:
                for loop in f.loops: out[loop] = pair
            continue
        # A facet of something round has no edge of its own; a frame on each would show as stripes.
        sharp = sum(e.calc_length() for e, _ in border if abs(bend[frozenset(v.index for v in e.verts)]) > 20.)
        if width < .034 and sharp < .36 * around:
            for f in region:
                for loop in f.loops: out[loop] = (REACH, REACH)
            continue
        step = min(reach, .36 * width)
        if rounded(mesh, region, border, step, bend, out): continue
        outer = {v for e, _ in border for v in e.verts}
        places = {tuple(v.co) for v in outer}           # the step below moves these points inwards and puts new ones on the border
        made = bmesh.ops.inset_region(mesh, faces=region, use_boundary=True, use_even_offset=True, use_relative_offset=False, thickness=step, depth=0.)["faces"]
        for f in region:
            if not f.is_valid: continue
            for loop in f.loops: out[loop] = (REACH, REACH)
        for f in made:
            turn = 0.
            rim = [v for v in f.verts if v in outer]
            for a in rim:
                for b in rim:
                    turn = turn or bend.get(frozenset((a.index, b.index)), 0.) if a is not b else turn
            for loop in f.loops:
                at = 0. if tuple(loop.vert.co) in places else REACH
                out[loop] = (at, REACH) if turn > 6. else (REACH, at) if turn < -6. else (REACH, REACH)
    return out


def mark(obj, number, kind, reach=REACH):
    """The channels of one part."""
    mesh = bmesh.new()
    mesh.from_mesh(obj.data)
    mesh.verts.index_update()
    mesh.loops.layers.uv.verify()                       # the finish's own stays the first
    wear, part = mesh.loops.layers.uv.new("Wear"), mesh.loops.layers.uv.new("Part")
    keep = obj.get("fr_uv") == "keep"
    if obj.get("fr_wear", True) and not keep: near = frame(mesh, reach)
    else: near = {}
    # Large faces with many corners are cut here, so that every importer cuts them alike.
    for face in mesh.faces:
        for loop in face.loops:
            pair = near.get(loop, (REACH, REACH))
            loop[wear].uv = (pair[0], 1. - pair[1])
            loop[part].uv = (number, 1. - kind - (STANDS if obj.get("fr_stands") else 0.))
    bmesh.ops.triangulate(mesh, faces=[f for f in mesh.faces if len(f.verts) > 4], quad_method="BEAUTY", ngon_method="BEAUTY")
    mesh.to_mesh(obj.data)
    mesh.free()
    layers = obj.data.uv_layers
    layers.active_index = 0
    layers[0].active_render = True
    layers[0].name = "UVMap"                            # parts are joined by the names of their channels


def use(kit, kinds=None):
    """From now on the kit's own steps mark every part. kinds: {start of a part's name: what people do with it}."""
    kinds, count, before = kinds or {}, {}, kit._apply_modifiers

    finish = kit.finish

    def numbered(*args, **more):
        """Before the levels are copied, so that a part keeps its number at all of them. The levels of one part are counted apart."""
        for obj in kit.parts:
            name = obj.name.split(".")[0]
            key = (obj.get("fr_lods", "0"), name)
            count[key] = count.get(key, -1) + 1
            if "fr_number" not in obj: obj["fr_number"] = own(name, count[key])
        return finish(*args, **more)

    def applied(obj):
        before(obj)
        name = obj.name.split(".")[0]
        kind = obj.get("fr_kind")
        if kind is None: kind = next((k for start, k in kinds.items() if name.startswith(start)), PLAIN)
        mark(obj, obj["fr_number"] if "fr_number" in obj else own(name, 0), kind)

    kit._apply_modifiers, kit.finish = applied, numbered
    return kit
