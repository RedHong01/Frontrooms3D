"""The receiving bay for the Unreal build only: the container behind the building, the chocks for the wheels, and the machines round them.

A container of six yards for a truck with forks: walls of 12 gauge folded into vertical grooves so that they do not belly, a belt of channel
round the middle, pockets for the forks on gussets, a rolled rim, two lids of black polyethylene that sag between their ribs and hang on a
rod, and the dents of every collection. Outline, collision and sizes are Unity's (_struct_dock.py, dumpster). https://www.wastequip.com/products/commercial-dumpsters/front-load-dumpsters/

Blender axes: -y is the side the truck comes to, z up, the origin on the ground.
"""
import math
import random

import unreal_shapes as s
from unreal_building import Body, settled, unity
from unreal_building_services import outwards, reach, ribbon, turned
from unreal_shapes import Vector, tell
from unreal_wear import use

MODELS = {"structures_dumpster_front_load": ("Kit_DumpsterFrontLoad", "A"), "structures_wheel_chock": ("Kit_WheelChock", "A"),
          "structures_wheel_chock_hung": ("Kit_WheelChock_Hung", "A"), "structures_dock_leveler": ("Kit_DockLeveler", "A"), "structures_dock_bumper": ("Kit_DockBumper", "A"),
          "structures_dock_light_post": ("Kit_DockLightPost", "A"), "structures_hose_cabinet": ("Kit_HoseCabinet", "A"), "structures_floor_machine": ("Kit_FloorMachine", "A"),
          "structures_mop_sink": ("Kit_MopSink", "A")}
SMOOTH_ANGLE, REFINE = 34., False
SLOTS, VARIANTS = {}, {}
GREEN, STEEL, BLACK = "Prop_DumpsterGreen", "Prop_SteelBlack", "Prop_PlasticBlack"
HW = .990


def front_at(z, slope):
    """The front wall: upright below, leaning back above."""
    low, high = slope
    return -.840 if z <= low[1] else low[0] + (high[0] - low[0]) * (z - low[1]) / (high[1] - low[1])


def wall(kit, name, at, across, up, dents, grooves, lods):
    """A sheet drawn over a grid: at(u, v, out) places it; grooves are (where, half width, depth); dents (u, v, wide, high, deep)."""
    body = Body()
    us = sorted({round(u, 4) for u in across + [g + d for g, w, _ in grooves for d in (-w, -w * .45, w * .45, w)]})
    rows = []
    for v in up:
        row = []
        for u in us:
            out = 0.
            for g, w, deep in grooves:
                d = abs(u - g)
                if d < w: out -= deep * min(1., (w - d) / (w * .55))
            for du, dv, wide, high, deep in dents: out -= deep * math.exp(-((u - du) / wide) ** 2 - ((v - dv) / high) ** 2)
            row.append(body.mesh.verts.new(at(u, v, out)))
        rows.append(row)
    want = at(0., up[0], 1.) - at(0., up[0], 0.)
    for a, b in zip(rows, rows[1:]):
        for i in range(len(a) - 1):
            face = body.mesh.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
            face.normal_update()
            if face.normal.dot(want) < 0.: face.normal_flip()
    return body.made(kit, name, GREEN, lods, wear=False)


def build_DumpsterFrontLoad(kit):
    import importlib
    settled(kit)
    s.dress(kit, "Kit_DumpsterFrontLoad")
    unity = importlib.import_module("_struct_dock")
    profile = [(-p[0], p[1]) for p in unity._du_profile(2)]
    top_front = min((p for p in profile if p[1] > 1.5), key=lambda p: p[0])
    low = max((p for p in profile if p[0] < -.80), key=lambda p: p[1])
    slope, top_back = (low, top_front), max(profile, key=lambda p: p[1])
    roof = lambda y: top_front[1] + (top_back[1] - top_front[1]) * (y - top_front[0]) / (top_back[0] - top_front[0])
    for lv in (0, 1, 2):
        lods, luck = str(lv), random.Random(6)
        span = lambda a, b, n: [a + (b - a) * k / n for k in range(n + 1)]
        dents = lambda n, w, a, b, deep: [(luck.uniform(-w, w), luck.uniform(a, b), luck.uniform(.05, .17), luck.uniform(.05, .15), luck.uniform(.3, 1.) * deep) for _ in range(n)] if lv == 0 else []
        nu, nv = ((20, 11), (4, 3), (1, 1))[lv]
        # Front and back, with their grooves.
        grooves = [(x, .034, .016) for x in (-.66, -.33, 0., .33, .66)] if lv < 2 else []
        lower = lambda u, v, o=0.: Vector((u, -.840 - o, v))
        wall(kit, "front", lower, span(-HW, HW, nu), span(.130, low[1], nv), dents(7, .85, .25, .95, .020), grooves, lods)
        lean = math.atan2(top_front[0] - low[0], top_front[1] - low[1])
        sloped = lambda u, v, o=0.: Vector((u, front_at(v, slope) - o * math.cos(lean), v + o * math.sin(lean)))
        wall(kit, "slope", sloped, span(-HW, HW, nu), span(low[1], top_front[1], max(1, nv // 2)), dents(5, .85, low[1] + .1, top_front[1] - .1, .016), [], lods)
        wall(kit, "back", lambda u, v, o=0.: Vector((-u, .840 + o, v)), span(-HW, HW, nu), span(.130, top_back[1], nv), dents(4, .85, .3, 1.5, .012), grooves, lods)
        # The sides follow the outline.
        for sign in (1., -1.):
            body, n = Body(), (16, 4, 1)[lv]
            hits = [(luck.uniform(-.7, .7), luck.uniform(.2, 1.4), luck.uniform(.06, .2), luck.uniform(.05, .16), luck.uniform(.006, .020)) for _ in range(7)] if lv == 0 else []
            rows, heights = [], sorted({.130, low[1]} | set(span(.130, top_front[1], (12, 3, 1)[lv])))
            for z in heights:
                a, b = front_at(z, slope), .840
                rows.append([body.mesh.verts.new(Vector((sign * (HW - sum(d * math.exp(-((y - dy) / w) ** 2 - ((z - dz) / h) ** 2) for dy, dz, w, h, d in hits)), y, z))) for y in span(a, b, n)])
            last = [body.mesh.verts.new(Vector((sign * HW, y, roof(y)))) for y in span(top_front[0], .840, n)]
            rows.append(last)
            for a, b in zip(rows, rows[1:]):
                for i in range(n):
                    points = (a[i], a[i + 1], b[i + 1], b[i])
                    if (points[1].co - points[2].co).length < 1e-5 or (points[0].co - points[3].co).length < 1e-5: points = [p for k, p in enumerate(points) if k != (3 if (points[0].co - points[3].co).length < 1e-5 else 2)]
                    if len(set(points)) < 3: continue
                    face = body.mesh.faces.new(points)
                    face.normal_update()
                    if face.normal.x * sign < 0.: face.normal_flip()
            body.made(kit, "side", GREEN, lods, wear=False)
        floor = Body()
        floor.fill([(-HW, -.840), (HW, -.840), (HW, .840), (-HW, .840)], [], lambda u, v, w=0.: Vector((u, -v, .130 - w)))
        floor.made(kit, "floor", GREEN, lods, wear=False)
        # Skids of channel, turned up at their ends.
        for x in (-.62, .62):
            line = [(x, -.850, .075), (x, -.810, .006), (x, .810, .006), (x, .850, .075)] if lv < 2 else [(x, -.850, .006), (x, .850, .006)]
            ribbon(Body(), line, .050, .010, Vector((1., 0., 0.))).made(kit, "skid", STEEL, lods, wear=False)
            if lv < 2:
                for side in (-.050, .050): outwards(slab(Body(), (x + side - .004, x + side + .004), (-.806, .806), (.004, .131)).made(kit, "skid web", STEEL, lods, wear=False))
        # The rolled rim.
        if lv < 2:
            back_z, front_z = top_back[1] + .012, top_front[1]
            path = [(-HW - .010, top_front[0] - .006, front_z), (HW + .010, top_front[0] - .006, front_z), (HW + .010, .846, back_z), (-HW - .010, .846, back_z), (-HW - .010, top_front[0] - .006, front_z)]
            for a, b in zip(path, path[1:]): s.cable(kit, "rim", GREEN, [a, tuple((p + q) / 2. for p, q in zip(a, b)), b], .0195, (10, 6)[lv], lods)
            # A belt of folded channel, and posts at the corners.
            for z, h in ((.620, .045),):
                profile_ = [(0., -h - .012), (.0120, -h), (.0120, h), (0., h + .012)]
                for a, b, n_ in (((-HW, -.840), (HW, -.840), (0., -1.)), ((HW, -.840), (HW, .840), (1., 0.)), ((-HW, -.840), (-HW, .840), (-1., 0.))):
                    # Mitred at the front corners, cut off square and closed at the back.
                    belt, way = Body(), Vector((b[0] - a[0], b[1] - a[1])).normalized()
                    rows = [[belt.mesh.verts.new(Vector((p[0] + (n_[0] + way.x * end) * o, p[1] + (n_[1] + way.y * end) * o, z + v))) for o, v in profile_] for p, end in ((a, -1.), (b, 1. if n_[0] == 0. else 0.))]
                    for i in range(3): belt.mesh.faces.new((rows[0][i], rows[0][i + 1], rows[1][i + 1], rows[1][i]))
                    if n_[0]:
                        back = belt.mesh.faces.new(rows[1])
                        back.normal_update()
                        if back.normal.y < 0.: back.normal_flip()
                    for face in belt.mesh.faces:
                        face.normal_update()
                        if face.normal.dot(Vector((n_[0], n_[1], 0.))) < -1e-4: face.normal_flip()
                    belt.made(kit, "belt", GREEN, lods, wear=False)
        # The pockets, flared at their mouths, on gussets; the forks have scraped their lips open.
        for sign in (1., -1.):
            x0, x1 = HW, HW + .084
            stations = [(-.860, .012), (-.820, .0), (.545, 0.)] if lv < 2 else [(-.860, 0.), (.545, 0.)]
            tube = Body()
            for inside in ((False, True) if lv < 2 else (False,)):
                t = .006 if inside else 0.
                rows = []
                for y, flare in stations:
                    a, b, c, d = x0 - .002 + (t if not inside else t), x1 - t + flare * .0, .880 + t - flare, 1.100 - t + flare
                    rows.append([tube.mesh.verts.new(Vector((sign * x, y, z))) for x, z in ((a, c), (b, c), (b, d), (a, d))])
                for p, q in zip(rows, rows[1:]):
                    for i in range(4):
                        face = tube.mesh.faces.new((p[i], p[(i + 1) % 4], q[(i + 1) % 4], q[i]))
                        face.normal_update()
                        middle = Vector((sign * (x0 + x1) / 2., face.calc_center_median().y, .990))
                        if (face.normal.dot(face.calc_center_median() - middle) < 0.) != inside: face.normal_flip()
                if inside: lip = rows
                else: outer = rows
            if lv < 2:
                for end in (0, -1):
                    for i in range(4):
                        face = tube.mesh.faces.new((outer[end][i], outer[end][(i + 1) % 4], lip[end][(i + 1) % 4], lip[end][i]))
                        face.normal_update()
                        if face.normal.y * (-1. if end == 0 else 1.) < 0.: face.normal_flip()
            else: tube.mesh.faces.new(outer[0])
            tube.made(kit, "fork pocket", GREEN, lods, wear=False)
            if lv < 2:
                for y in (-.70, -.20, .40):
                    gusset = Body()
                    outline = [(x0, .640), (x0, .880), (x1 - .004, .880), (x1 - .004, .862)]
                    rows = [[gusset.mesh.verts.new(Vector((sign * x, y + d, z))) for x, z in outline] for d in (-.004, .004)]
                    for row in rows: gusset.mesh.faces.new(row)
                    for i in range(4): gusset.mesh.faces.new((rows[0][i], rows[0][(i + 1) % 4], rows[1][(i + 1) % 4], rows[1][i]))
                    outwards(gusset.made(kit, "gusset", GREEN, lods, wear=False))
        # The lids: blown in one piece, ribs across the run of the rain, a turned-down lip, a sag in the middle and one corner that curled in the sun.
        for sign in (1., -1.):
            lid(kit, sign, top_back, top_front, lv, lods)
        if lv < 2:
            s.cable(kit, "lid rod", STEEL, [(-.975, .868, 1.768), (0., .868, 1.768), (.975, .868, 1.768)], .0068, (8, 5)[lv], lods)
            for x in (-.90, -.50, -.09, .09, .50, .90): outwards(slab(Body(), (x - .022, x + .022), (.846, .886), (1.744, 1.784)).made(kit, "hinge ear", STEEL, lods, wear=False))
            for x in (-.70, -.30, .30, .70):
                ear = Body()
                turned(ear, lambda u, v, w=0., x=x: Vector((x + w, .868 + u, 1.768 + v)), [(.0070, .045), (.0155, .045), (.0155, -.045), (.0070, -.045)], (12, 8)[lv])
                outwards(ear.made(kit, "lid knuckle", BLACK, lods, wear=False))
            plug = Body()
            turned(plug, lambda u, v, w=0.: Vector((-HW - w, -.70 + u, .220 + v)), [(.0001, .022), (.0170, .022), (.0180, .0200), (.0180, .0120), (.0290, .0110), (.0300, 0.)], (18, 8)[lv])
            outwards(plug.made(kit, "drain plug", STEEL, lods, wear=False))
    reach(kit, "Kit_DumpsterFrontLoad", .006)


def slab(body, xs, ys, zs):
    v = [body.mesh.verts.new(Vector((x, y, z))) for x in xs for y in ys for z in zs]
    for f in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)): body.mesh.faces.new([v[i] for i in f])
    return body


def lid(kit, sign, back, front, lv, lods):
    luck = random.Random(40 + int(sign))
    x0, x1 = .006, .984
    y0, y1 = .858, -.398                                    # from the rod to the lip
    plane_z = lambda y: 1.776 + (1.662 - 1.776) * (y - y0) / (y1 - y0)
    ribs = [x0 + (x1 - x0) * (k + .5) / 5. for k in range(5)] if lv < 2 else []
    nx = []
    for r in ribs: nx += [r - .060, r - .046, r + .046, r + .060]
    nx = [x0, x0 + .012] + nx + [x1 - .012, x1] if lv < 2 else [x0, x1]
    ny = [y0 + (y1 - y0) * k / (10, 3, 1)[lv] for k in range((10, 3, 1)[lv] + 1)]
    body, rows = Body(), []
    for j, y in enumerate(ny):
        row, t = [], (y - y0) / (y1 - y0)
        for x in nx:
            u = (x - x0) / (x1 - x0)
            up = .0125 if any(abs(x - r) < .050 for r in ribs) and .06 < t < .94 else 0.
            sag = -.0110 * math.sin(math.pi * u) * math.sin(math.pi * min(1., t * 1.05)) * (1. if lv == 0 else .8)
            curl = (.0060 * max(0., u - .70) / .30 * max(0., t - .72) / .28) if sign > 0. else 0.
            row.append(body.mesh.verts.new(Vector((sign * x, y, plane_z(y) + up + sag + curl))))
        rows.append(row)
    lip = [body.mesh.verts.new(Vector((v.co.x, y1 - .012, v.co.z - .008))) for v in rows[-1]]
    hem = [body.mesh.verts.new(Vector((v.co.x, y1 - .014, v.co.z - .046))) for v in rows[-1]]
    for a, b in list(zip(rows, rows[1:])) + [(rows[-1], lip), (lip, hem)]:
        for i in range(len(a) - 1):
            face = body.mesh.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
            face.normal_update()
            if face.normal.dot(Vector((0., -.4, 1.))) < 0.: face.normal_flip()
    # Its edge, turned down at the sides too: at the outer one as far as the middle of the rim, or one looks through under the lid.
    rim = lambda y: front[1] + (back[1] + .012 - front[1]) * (y - front[0]) / (.846 - front[0])
    for column, out in ((0, -1.), (-1, 1.)):
        edge = [row[column] for row in rows]
        low = [body.mesh.verts.new(Vector((v.co.x, v.co.y, min(v.co.z - .020, rim(v.co.y)) if out > 0. else v.co.z - .020))) for v in edge]
        for i in range(len(edge) - 1):
            face = body.mesh.faces.new((edge[i], edge[i + 1], low[i + 1], low[i]))
            face.normal_update()
            if face.normal.x * out * sign < 0.: face.normal_flip()
        # The corner, as far as the lip at the front.
        face = body.mesh.faces.new((edge[-1], lip[column], hem[column], low[-1]))
        face.normal_update()
        if face.normal.x * out * sign < 0.: face.normal_flip()
    body.made(kit, "lid", BLACK, lods, wear=False)
    if lv == 0:
        # Two holes for the hand are moulded as a bar.
        grip = [(sign * (x0 + x1) / 2. - .13, y1 - .010, 1.640), (sign * (x0 + x1) / 2. - .11, y1 - .034, 1.636), (sign * (x0 + x1) / 2. + .11, y1 - .034, 1.636), (sign * (x0 + x1) / 2. + .13, y1 - .010, 1.640)]
        s.cable(kit, "lid grip", BLACK, s.curve(grip, 4), .0095, 8, lods)


def chock(name, script, hung):
    """A truck's chock, moulded in one piece of rubber: hollow towards the tyre, with ribs across, a heel as high as it is wide, and a forged eye
    cast into its back for the chain. Unity's outline crosses itself (_struct_dock.py, _chock_profile: the arc's middle lies too near), so this is
    the same toe, heel and radius with the arc where it meets both. Hook, hook plate and the lighter levels' chain are Unity's."""
    def build(kit):
        import importlib
        D = importlib.import_module("_struct_dock")
        use(kit)
        unity(kit, script, ("chock", "grip ribs", "chock eye", "eye boss", "chock chain", "chock chain tube"))
        w, h, l = D.CH
        move = D._hung_xf if hung else lambda p: p
        place = lambda p: Vector((-move(p)[0], -move(p)[2], move(p)[1]))
        r, cz, cy = .50, .3147, .4746
        for lv in (0, 1, 2):
            lods, n = str(lv), (9, 4, 2)[lv]
            a0, a1 = math.atan2(.012 - cy, l / 2. - cz), math.atan2(h - .012 - cy, -l / 2. + .030 - cz)
            arc = [(cz + r * math.cos(a), cy + r * math.sin(a)) for a in (a0 + (a1 - a0) * k / n for k in range(n + 1))]
            line = [(-l / 2., 0.), (l / 2., 0.)] + arc + [(-l / 2. + .012, h), (-l / 2., h - .012)]
            body = Body()
            rows = [[body.mesh.verts.new(place((x, y, z))) for z, y in line] for x in (-w / 2., w / 2.)]
            for i in range(len(line)): body.mesh.faces.new((rows[0][i], rows[0][(i + 1) % len(line)], rows[1][(i + 1) % len(line)], rows[1][i]))
            for row in rows: body.mesh.faces.new(row)
            part = outwards(body.made(kit, "chock", D.RUBBER, lods, number=.61, wear=False))
            if lv == 0:
                edge = part.modifiers.new("edge", "BEVEL")
                edge.width, edge.segments, edge.limit_method, edge.angle_limit = .0045, 3, "ANGLE", math.radians(32.)
                for k in range(1, n, 2):
                    a = a0 + (a1 - a0) * (k + .2) / n
                    z, y = cz + r * math.cos(a), cy + r * math.sin(a)
                    rib = Body()
                    half = [(-.0045, -.0020), (-.0030, .0034), (.0030, .0034), (.0045, -.0020)]                # along the face, out of it
                    ends = [[rib.mesh.verts.new(place((x, y - math.sin(a) * o + math.cos(a) * t, z - math.cos(a) * o - math.sin(a) * t))) for t, o in half] for x in (-w / 2. + .012, w / 2. - .012)]
                    for i in range(4): rib.mesh.faces.new((ends[0][i], ends[0][(i + 1) % 4], ends[1][(i + 1) % 4], ends[1][i]))
                    for row in ends: rib.mesh.faces.new(row)
                    outwards(rib.made(kit, "grip rib", D.RUBBER, lods, number=.61, wear=False))
            # The eye: a ring that stands out of the back, half of it cast into the rubber.
            eye = (0., h * .62, -l / 2. - .012)
            if lv < 2:
                turns, sides = (20, 8)[lv], (8, 5)[lv]
                ring, rows = Body(), []
                for k in range(turns):
                    a = 2. * math.pi * k / turns
                    rows.append([ring.mesh.verts.new(place((eye[0] + (.020 + .0055 * math.cos(b)) * math.cos(a), eye[1] + .0055 * math.sin(b), eye[2] + (.020 + .0055 * math.cos(b)) * math.sin(a)))) for b in (2. * math.pi * i / sides for i in range(sides))])
                for a, b in zip(rows, rows[1:] + rows[:1]):
                    for i in range(sides): ring.mesh.faces.new((a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i]))
                outwards(ring.made(kit, "chock eye", STEEL, lods, number=.3, wear=False))
            before = len(kit.parts)
            if hung:
                # Taut from the hook to the eye: six links, the first round the hook, the last round the ring.
                first, last = Vector((0., -.0195, .0455)), Vector((0., move((0., eye[1], eye[2] - .020))[1] + .0095, move((0., eye[1], eye[2] - .020))[2]))
                way = (last - first).normalized()
                path = [tuple(first - way * .015), tuple(first + way * .162)]
            else:
                start = Vector((0., eye[1] - .0100, eye[2] - .0200))
                path = [tuple(start + Vector((0., .0145, .003))), (.02, .012, -l / 2. - .085), (.06, .006, -l / 2. - .20), (.03, .006, -l / 2. - .36), (-.04, .006, -l / 2. - .458)]
            D.chain_along(kit, "chock chain", path, D.CHAIN, lv, wire=.003, inner=(.030, .012), q0=(8, 4), q1=(4, 3), up=(1., 0., 0.) if hung else (0., 1., 0.), tube_lv=2)
            for part in kit.parts[before:]: tell(part, lods, number=.5, wear=False)
        reach(kit, name, .002)
    return build


build_WheelChock = chock("Kit_WheelChock", "structures_wheel_chock", False)
build_WheelChock_Hung = chock("Kit_WheelChock_Hung", "structures_wheel_chock_hung", True)


def machine(script):
    """Near by what gen_unreal_props.py makes of every model that was not built anew: round edges and the wear of years. From afar Unity's own two
    lighter levels: they were drawn by hand, while thinning pulls corners out of place. Not for scripts with LOD_LEVELS, whose far levels were made
    after the script (the mop racks)."""
    def build(kit):
        import importlib
        import gen_unreal_props as pipeline
        import unreal_wear as wear
        near, _ = pipeline.used(kit.name, importlib.import_module(script), (), "")
        use(kit)
        unity(kit, script, ("*",))
        for part in kit.parts:
            for k, finish in enumerate(part.data.materials):
                name = finish.name.split(".")[0]
                if name in wear.WORN: part.data.materials[k] = kit._material(wear.worn(name))
        kit._uv_metres = near._uv_metres
        kit.parts[:0] = near.parts
    return build


build_DockLeveler, build_DockBumper, build_DockLightPost = machine("structures_dock_leveler"), machine("structures_dock_bumper"), machine("structures_dock_light_post")
build_HoseCabinet, build_FloorMachine, build_MopSink = machine("structures_hose_cabinet"), machine("structures_floor_machine"), machine("structures_mop_sink")
