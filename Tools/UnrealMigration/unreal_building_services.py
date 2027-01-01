"""What hangs under the slab, for the Unreal build only: sheet metal duct with its slips, drives and creases, its straps and collars, and the
sprinkler main with its grooved couplings.

A panel of duct is never flat: it is creased from corner to corner so that it does not drum. Lengths meet in flat slips above and below and
in drive cleats at the sides, whose ends are hammered over the corners; somebody brushed sealer along every joint. Two corners carry the lock
seam that closes the sheet. Sizes, axes and ends are Unity's (_struct_run.py, run_sprinkler_main.py).

Blender axes: a duct starts at the origin on its own axis and runs to -y; the main runs to +x.
"""
import math
import random

import kitlib
import unreal_shapes as s
from unreal_building import Body, unity
from unreal_shapes import Vector, tell

MODELS = {"structures_duct_3m": ("Kit_Duct_3m", "A"), "structures_duct_1500": ("Kit_Duct_1500", "A"), "structures_duct_0500": ("Kit_Duct_0500", "A"),
          "structures_duct_hanger": ("Kit_DuctHanger", "A"), "structures_duct_wall_collar": ("Kit_DuctWallCollar", "A"),
          "run_sprinkler_main": ("Kit_SprinklerMain_3m", "A"), "run_pipe_hanger": ("Kit_PipeHanger_Band", "A"), "structures_riser_pipe_3m": ("Kit_RiserPipe_3m", "A"),
          "structures_riser_pipe_tee": ("Kit_RiserPipe_Tee", "A"), "structures_riser_clamp": ("Kit_RiserClamp", "A"), "run_sprinkler_head": ("Kit_SprinklerHead_Upright", "A"),
          "run_cable_tray": ("Kit_CableTray_3m", "A"), "structures_sprinkler_main_slope8": ("Kit_SprinklerMain_Slope8", "A"), "structures_riser_pipe_3m_galv2": ("Kit_RiserPipe_3m_Galv2", "A")}
SMOOTH_ANGLE, REFINE = 32., False
SLOTS, VARIANTS = {}, {}
SHEET, STRAP, SEALER, BLACK, RED = "Prop_DoorSlatGalv", "RunB_GalvSteel", "Prop_PlasticGrey", "Prop_SteelBlack", "RunB_SprinklerRed"
for _name, _colour, _rough in ((SHEET, (.60, .61, .60), .45), (STRAP, (.60, .61, .60), .42), (SEALER, (.22, .22, .22), .7), (BLACK, (.10, .10, .10), .5), (RED, (.36, .02, .012), .52)): kitlib.register_slot(_name, _colour, _rough)

HW, HH = .3048, .1524                                  # half the duct's width and height


def face_of(side):
    """A side of the duct as (across, along the run from the origin, out): and how far it reaches across."""
    return {"top": (lambda u, v, w=0.: Vector((u, -v, HH + w)), HW), "under": (lambda u, v, w=0.: Vector((-u, -v, -HH - w)), HW),
            "right": (lambda u, v, w=0.: Vector((HW + w, -v, -u)), HH), "left": (lambda u, v, w=0.: Vector((-HW - w, -v, u)), HH)}[side]


def sheet(body, points, ahead):
    """A flat piece with corners of its own, so that a crease stays a crease."""
    face = body.mesh.faces.new([body.mesh.verts.new(p) for p in points])
    face.normal_update()
    if face.normal.dot(ahead) < 0.: face.normal_flip()


def formed(body, plane, profile, low, high, ends=True):
    """A folded strip: a profile of (along the run, out) drawn across from low to high."""
    ahead = plane(0., 0., 1.) - plane(0., 0., 0.)
    rows = [[body.mesh.verts.new(plane(u, v, w)) for v, w in profile] for u in (low, high)]
    middle = plane((low + high) / 2., sum(p[0] for p in profile) / len(profile), -.002)
    made = [body.mesh.faces.new((rows[0][i], rows[0][i + 1], rows[1][i + 1], rows[1][i])) for i in range(len(profile) - 1)]
    if ends: made += [body.mesh.faces.new(row) for row in rows]
    for face in made:
        face.normal_update()
        if face.normal.dot(face.calc_center_median() - middle) < 0.: face.normal_flip()


def head(kit, plane, at, lods, slot, across=.0079, turn=0., washer=.0062):
    """A self-drilling screw: a hexagon on its washer."""
    u0, v0 = at
    ring = lambda r, w, n, a=0.: [plane(u0 + r * math.cos(a + 2. * math.pi * k / n), v0 + r * math.sin(a + 2. * math.pi * k / n), w) for k in range(n)]
    body, r = Body(), across / math.sqrt(3.)
    points = [ring(r * .84, .0050, 6, turn), ring(r, .0043, 6, turn), ring(r, .0012, 6, turn)]
    body.rings(points)
    body.fill([(u0 + r * .84 * math.cos(turn + math.pi * k / 3.), v0 + r * .84 * math.sin(turn + math.pi * k / 3.)) for k in range(6)], [], plane, .0050)
    body.rings([ring(r * .9, .0013, 10), ring(washer, .0011, 10), ring(washer, 0., 10)])
    import bmesh
    bmesh.ops.recalc_face_normals(body.mesh, faces=body.mesh.faces[:])
    body.made(kit, "screw", slot, lods, wear=False)


def duct(name, length, sections):
    def build(kit):
        s.dress(kit, name)
        luck = random.Random(name)
        step = length / sections
        for lv in (0, 1, 2):
            lods = str(lv)
            skin = Body()
            if lv == 2:
                for side in ("top", "under", "right", "left"):
                    plane, half = face_of(side)
                    sheet(skin, [plane(-half, 0.), plane(half, 0.), plane(half, length), plane(-half, length)], plane(0., 0., 1.) - plane(0., 0., 0.))
                skin.made(kit, "duct", SHEET, lods, wear=False)
                continue
            r = .0022
            for part in range(sections):
                a, b = part * step, (part + 1) * step
                for side in ("top", "under", "right", "left"):
                    plane, half = face_of(side)
                    ahead, flat = plane(0., 0., 1.) - plane(0., 0., 0.), half - r
                    near, far = a + .030, b - .040
                    sheet(skin, [plane(-flat, a), plane(flat, a), plane(flat, near), plane(-flat, near)], ahead)
                    sheet(skin, [plane(-flat, far), plane(flat, far), plane(flat, b), plane(-flat, b)], ahead)
                    rise = (.0076 if side == "top" else .0066 if side == "under" else .0029) * luck.uniform(.8, 1.1)
                    peak = (flat * luck.uniform(-.05, .05), (near + far) / 2. + .03 * luck.uniform(-1., 1.), min(rise, .0029 if side in ("right", "left") else .0078))
                    corners = [(-flat, near), (flat, near), (flat, far), (-flat, far)]
                    if side in ("right", "left") or length < 1.:
                        # Twelve inches need no crease to keep still, and the straps of the hangers and the collar at the wall lie there.
                        sheet(skin, [plane(*p) for p in corners], ahead)
                        continue
                    for p, q in zip(corners, corners[1:] + corners[:1]): sheet(skin, [plane(*p), plane(*q), plane(*peak)], ahead)
                # The bends at the four corners.
                for sx, sz in ((1, 1), (-1, 1), (-1, -1), (1, -1)):
                    steps = (2, 1)[lv]
                    arc = [(sx * (HW - r + r * math.cos(t)), sz * (HH - r + r * math.sin(t))) for t in (math.pi / 2. * k / steps for k in range(steps + 1))]
                    for p, q in zip(arc, arc[1:]): sheet(skin, [Vector((p[0], -a, p[1])), Vector((q[0], -a, q[1])), Vector((q[0], -b, q[1])), Vector((p[0], -b, p[1]))], Vector((sx, 0., sz)))
            # Not joined at the creases: joined, they would be shaded round.
            tell(kit._new_object("duct", skin.mesh, SHEET, "metres", "xz"), lods, wear=False)
            joints, glue = Body(), Body()
            for part in range(sections):
                end = (part + 1) * step
                for side in ("top", "under"):
                    plane, half = face_of(side)
                    # The slip: a flat pocket with its hem turned back.
                    line = [(end - .0250, 0.), (end - .0248, .0036), (end - .0240, .0042), (end - .0180, .0042), (end - .0172, .0056), (end - .0068, .0058), (end - .0060, .0042), (end - .0004, .0040), (end, 0.)]
                    formed(joints, plane, line if lv == 0 else line[::2], -half + .003, half - .003)
                for side in ("right", "left"):
                    plane, half = face_of(side)
                    line = [(end - .0250, 0.), (end - .0252, .0018), (end - .0238, .0030), (end - .0012, .0030), (end + .0000, .0018), (end - .0002, 0.)]
                    formed(joints, plane, line if lv == 0 else [line[0], line[2], line[3], line[5]], -half - .0015, half + .0015)
                    if lv == 0:
                        # Its ends, hammered over the corners.
                        sx = 1. if side == "right" else -1.
                        for sz in (1., -1.):
                            bent = .0035 * luck.random()
                            tab = [(HW - .0165, HH + .0050 + bent * .4), (HW - .002, HH + .0060), (HW + .0024, HH + .0042), (HW + .0030, HH - .004)]
                            for p, q in zip(tab, tab[1:]): sheet(joints, [Vector((sx * p[0], -end + .0240, sz * p[1])), Vector((sx * q[0], -end + .0240, sz * q[1])), Vector((sx * q[0], -end + .0012, sz * q[1])), Vector((sx * p[0], -end + .0012, sz * p[1]))], Vector((sx * .5, 0., sz)))
                # Sealer, put on with a brush.
                for side in ("top", "under", "right", "left"):
                    plane, half = face_of(side)
                    n = (11, 4)[lv]
                    for edge, way in ((end - .0250, -1.), (end, 1.)):
                        if way > 0. and part == sections - 1: continue
                        rows = []
                        for k in range(n + 1):
                            u, wide = -half + 2. * half * k / n, luck.uniform(.012, .034)
                            rows.append((plane(u, edge - way * .006, .0062 if side in ("top", "under") else .0031), plane(u, edge + way * .004, .0022), plane(u, edge + way * wide, .0006)))
                        for p, q in zip(rows, rows[1:]):
                            for i in (0, 1): glue_face(glue, [p[i], q[i], q[i + 1], p[i + 1]], plane)
                if lv == 0:
                    for side, spots in (("top", (-.225, .012, .235)), ("under", (-.215, 0., .222)), ("right", (-.06, .07)), ("left", (-.07, .055))):
                        plane, half = face_of(side)
                        for u in spots: head(kit, lambda a_, b_, c_=0., plane=plane, side=side: plane(a_, b_, c_ + (.0042 if side in ("top", "under") else .0002)), (u + luck.uniform(-.01, .01), end - .0125 if side in ("top", "under") else end - .034), lods, STRAP, turn=luck.random())
            joints.made(kit, "joints", SHEET, lods, wear=False)
            glue.made(kit, "sealer", SEALER, lods, wear=False)
            # The lock seam along two corners.
            seam = Body()
            for side, at in (("left", HH), ("right", HH)):
                plane, half = face_of(side)
                line = [(at - .0110, 0.), (at - .0108, .0022), (at - .0095, .0029), (at - .0030, .0029), (at - .0004, .0012), (at - .0003, 0.)]
                rows = [[seam.mesh.verts.new(plane(u, v, w)) for u, w in line] for v in (.001, length - .001)]
                for i in range(len(line) - 1):
                    face = seam.mesh.faces.new((rows[0][i], rows[0][i + 1], rows[1][i + 1], rows[1][i]))
                    face.normal_update()
                    if face.normal.dot(plane(0., 0., 1.) - plane(0., 0., 0.)) < -.01: face.normal_flip()
            seam.made(kit, "lock seam", SHEET, lods, wear=False)
        reach(kit, name, .0035)
    return build


def glue_face(body, points, plane):
    face = body.mesh.faces.new([body.mesh.verts.new(p) for p in points])
    face.normal_update()
    if face.normal.dot(plane(0., 0., 1.) - plane(0., 0., 0.)) < 0.: face.normal_flip()


def reach(kit, name, slack=.004):
    import json
    s.fits(kit, json.loads((s.library() / "Assets/Resources/Props/Models" / (name + ".json")).read_text(encoding="utf-8")), slack)


build_Duct_3m, build_Duct_1500, build_Duct_0500 = duct("Kit_Duct_3m", 3., 2), duct("Kit_Duct_1500", 1.5, 1), duct("Kit_Duct_0500", .5, 1)


def ribbon(body, line, half, thick, along=Vector((0., 1., 0.))):
    """Flat bar bent along a line in the plane across `along`, with the thickness of its steel."""
    line = [Vector(p) for p in line]
    rows = []
    for k, p in enumerate(line):
        way = (line[min(k + 1, len(line) - 1)] - line[max(k - 1, 0)]).normalized()
        out = along.cross(way).normalized()
        rows.append([body.mesh.verts.new(p + along * a + out * b) for a, b in ((-half, -thick / 2.), (half, -thick / 2.), (half, thick / 2.), (-half, thick / 2.))])
    for a, b in zip(rows, rows[1:]):
        for i in range(4): body.mesh.faces.new((a[i], a[(i + 1) % 4], b[(i + 1) % 4], b[i]))
    body.mesh.faces.new(rows[0][::-1])
    body.mesh.faces.new(rows[-1])
    import bmesh
    bmesh.ops.recalc_face_normals(body.mesh, faces=body.mesh.faces[:])
    return body


def bends(points, radius, steps):
    """A line with its corners rounded."""
    points = [Vector(p) for p in points]
    out = [points[0]]
    for a, b, c in zip(points, points[1:], points[2:]):
        p, q = b + (a - b).normalized() * radius, b + (c - b).normalized() * radius
        out += [p * (1 - t) ** 2 + b * 2 * t * (1 - t) + q * t * t for t in (k / steps for k in range(steps + 1))]
    out.append(points[-1])
    return [p for k, p in enumerate(out) if k == 0 or (p - out[k - 1]).length > 2e-5]


def build_DuctHanger(kit):
    """Straps of galvanised steel, bent by hand over the edge of a bench: round at the turns, screwed to the duct and pinned to the slab."""
    s.dress(kit, "Kit_DuctHanger")
    for lv in (0, 1, 2):
        lods = str(lv)
        for sx in (1., -1.):
            line = [(sx * .2565, 0., -.1534), (sx * .3058, 0., -.1534), (sx * .3058, 0., .3018), (sx * .3552, 0., .3018)]
            if lv < 2: line = bends(line, .0035, (4, 2)[lv])
            ribbon(Body(), line, .0127, .0012).made(kit, "strap", STRAP, lods, wear=False)
            if lv: continue
            side = (lambda u, v, w=0.: Vector((.3064 + w, u, v))) if sx > 0. else (lambda u, v, w=0.: Vector((-.3064 - w, -u, v)))
            head(kit, side, (.002, .0700), lods, STRAP, turn=.3)
            head(kit, side, (-.002, -.0900), lods, STRAP, turn=.9)
            head(kit, lambda u, v, w=0., sx=sx: Vector((sx * .2748 + u, -v, -.1540 - min(w, .0020) * .9)), (0., 0.), lods, STRAP, turn=.5)
            # A powder-driven pin with its washer.
            ring = lambda r, w, sx=sx: [Vector((sx * .3398 + u, -v, .3012 - w)) for u, v in s.circle(r, 12)]
            Body().rings([ring(.0022, .0042), ring(.0040, .0036), ring(.0040, .0016), ring(.0095, .0014), ring(.0095, 0.)]).fill(s.circle(.0022, 12), [], lambda u, v, w=0., sx=sx: Vector((sx * .3398 + u, -v, .3012 - w)), .0042).made(kit, "pin", BLACK, lods, wear=False)
    reach(kit, "Kit_DuctHanger")


def build_DuctWallCollar(kit):
    """Four angles round the duct where it goes through a fire wall, mitred at the corners, one leg on the wall and one on the duct."""
    s.dress(kit, "Kit_DuctWallCollar")
    g, t = .038, .0016
    for lv in (0, 1, 2):
        lods = str(lv)
        # An angle's section: (out from the duct, out from the wall), with a round heel.
        line = [(g, 0.), (g, t), (t + .0016, t), (t + .0005, t + .0005), (t, t + .0016), (t, g), (0., g)] if lv == 0 else [(g, 0.), (g, t), (t, t), (t, g), (0., g)]
        for across, half in ((False, HH), (True, HW)):
            for sign in (1., -1.):
                body = Body()
                rows = []
                for end in (-1., 1.):
                    row = []
                    for out, off in line:
                        side = (HW if across else HH) + out
                        reach_ = end * (half if not across else HW) if False else end * ((HW if not across else HH) + out)
                        x, z = (sign * (HW + out), reach_) if across else (reach_, sign * (HH + out))
                        row.append(body.mesh.verts.new(Vector((x, -off, z))))
                    rows.append(row)
                for i in range(len(line) - 1):
                    face = body.mesh.faces.new((rows[0][i], rows[0][i + 1], rows[1][i + 1], rows[1][i]))
                    face.normal_update()
                    away = Vector((sign, -1., 0.)) if across else Vector((0., -1., sign))
                    if face.normal.dot(away) < 0.: face.normal_flip()
                body.made(kit, "collar", STRAP, lods, wear=False)
        if lv: continue
        for k in range(5):
            for sign in (1., -1.):
                plane = (lambda u, v, w=0.: Vector((u, -v, HH + t + w))) if sign > 0. else (lambda u, v, w=0.: Vector((u, -v, -HH - t - w)))
                head(kit, plane, (-.250 + .125 * k, .0230), lods, STRAP, turn=.4 * k, washer=.0058)
        for sign in (1., -1.):
            plane = (lambda u, v, w=0.: Vector((HW + t + w, -v, u))) if sign > 0. else (lambda u, v, w=0.: Vector((-HW - t - w, -v, u)))
            for u in (-.085, .085): head(kit, plane, (u, .0230), lods, STRAP, turn=2. * u, washer=.0058)
    reach(kit, "Kit_DuctWallCollar", .0045)


# ---------------------------------------------------------------- the sprinkler main
def turned(body, at, line, sides, arc=(0., 2. * math.pi)):
    """A skin round an axis: at(u, v, w) with w along the axis; line of (radius, w)."""
    a, b = arc
    whole = abs(b - a - 2. * math.pi) < 1e-6
    n = sides if whole else sides + 1
    rows = [[body.mesh.verts.new(at(r * math.cos(a + (b - a) * k / sides), r * math.sin(a + (b - a) * k / sides), w)) for k in range(n)] for r, w in line]
    for p, q in zip(rows, rows[1:]):
        for k in range(n if whole else n - 1): body.mesh.faces.new((p[k], p[(k + 1) % n], q[(k + 1) % n], q[k]))
    return rows


def coupling(kit, at, pipe, lv, lods, slot=RED, reach_=.0722):
    """Two cast halves over the grooves of two pipe ends, drawn together by track bolts: ribs at the edges, a gap between the halves."""
    import bmesh
    half = [(pipe - .0002, .0232), (pipe + .0052, .0228), (pipe + .0066, .0205), (pipe + .0066, .0165), (pipe + .0086, .0140), (pipe + .0090, .0060)]
    line = half + [(r, -w) for r, w in half[::-1]]
    if lv == 1: line = [half[0], half[2], half[4], (half[4][0], -half[4][1]), (half[2][0], -half[2][1]), (half[0][0], -half[0][1])]
    if lv == 2: line = [(pipe, .0220), (pipe + .0080, .0200), (pipe + .0080, -.0200), (pipe, -.0220)]
    body, split = Body(), (.0022 / (pipe + .0066) if lv == 0 else 0.)
    if lv < 2:
        for k in (0., math.pi):
            rows = turned(body, at, line, (16, 8)[lv], (k + split, k + math.pi - split))
            if lv: continue
            # Solid iron where the halves meet, in strips from edge to edge.
            for side in (0, -1):
                cut, last = [row[side] for row in rows], len(rows) - 1
                for i in range(len(rows) // 2 - 1): body.mesh.faces.new((cut[i], cut[i + 1], cut[last - i - 1], cut[last - i]))
    else: turned(body, at, line, 8)
    if lv < 2:
        for sign in (1., -1.):
            # The ears, one on each half, rounded where the mould was.
            for up in (1., -1.):
                ear = lambda d, w, sign=sign, up=up: [at(sign * (pipe + .0125 + u), up * (.0022 + w), v) for u, v in s.rounded(.0190 - 2. * d, .0270 - 2. * d, .0060 - d, (3, 1)[lv])]
                rows = [[body.mesh.verts.new(p) for p in ear(d, w)] for d, w in (((.0009, .0118), (0., .0108), (0., 0.)) if lv == 0 else ((0., .0115), (0., 0.)))]
                for p, q in zip(rows, rows[1:]):
                    for k in range(len(p)): body.mesh.faces.new((p[k], p[(k + 1) % len(p)], q[(k + 1) % len(p)], q[k]))
                body.mesh.faces.new(rows[0])
                body.mesh.faces.new(rows[-1][::-1])
    bmesh.ops.recalc_face_normals(body.mesh, faces=body.mesh.faces[:])
    body.made(kit, "coupling", slot, lods, wear=False)
    if lv == 0:
        # The gasket looks out of the gap.
        gum = Body()
        turned(gum, at, [(pipe - .0030, .0180), (pipe + .0022, .0180), (pipe + .0022, -.0180), (pipe - .0030, -.0180)], 18)
        outwards(gum.made(kit, "gasket", BLACK, lods, wear=False))
        for sign in (1., -1.):
            hold = lambda u, v, w=0., sign=sign: at(sign * (pipe + .0135) + u, w, v)
            bolt = Body()
            turned(bolt, hold, [(.0001, .0250), (.0040, .0245), (.0047, .0236), (.0047, .0140)], 10)
            turned(bolt, hold, [(.0001, -.0212), (.0060, -.0206), (.0076, -.0180), (.0076, -.0140)], 10)
            nut = [hold(.0088 * math.cos(math.pi * k / 3. + .2), .0088 * math.sin(math.pi * k / 3. + .2), w) for w in (.0216, .0140) for k in range(6)]
            v = [bolt.mesh.verts.new(p) for p in nut]
            for k in range(6): bolt.mesh.faces.new((v[k], v[(k + 1) % 6], v[6 + (k + 1) % 6], v[6 + k]))
            bolt.mesh.faces.new(v[:6])
            bmesh.ops.recalc_face_normals(bolt.mesh, faces=bolt.mesh.faces[:])
            bolt.made(kit, "track bolt", BLACK, lods, wear=False)


def build_SprinklerMain_3m(kit):
    s.dress(kit, "Kit_SprinklerMain_3m")
    along = lambda u, v, w=0.: Vector((w, u, v))
    for lv in (0, 1, 2):
        lods, sides, pipe = str(lv), (32, 16, 8)[lv], .0500
        import bmesh
        body = Body()
        # The groove near each end, rolled in, and the weld line of the pipe, ground flat.
        line = [(pipe, 0.), (pipe, 3.)] if lv else [(pipe, 0.), (pipe, .0140), (pipe - .0018, .0150), (pipe - .0018, .0220), (pipe, .0235), (pipe, 2.9765), (pipe - .0018, 2.9780), (pipe - .0018, 2.9850), (pipe, 2.9860), (pipe, 3.)]
        turned(body, along, line, sides)
        bmesh.ops.recalc_face_normals(body.mesh, faces=body.mesh.faces[:])
        if body.mesh.faces and sum(f.normal.dot(f.calc_center_median() - Vector((f.calc_center_median().x, 0., 0.))) for f in body.mesh.faces) < 0.:
            bmesh.ops.reverse_faces(body.mesh, faces=body.mesh.faces[:])
        body.made(kit, "main", RED, lods, wear=False)
        coupling(kit, lambda u, v, w=0.: Vector((w, v, u)), pipe, lv, lods)
    reach(kit, "Kit_SprinklerMain_3m", .0045)


def build_PipeHanger_Band(kit):
    """An adjustable band hanger: a strip sprung round the pipe, its ears pinched under a knurled swivel nut on a threaded rod."""
    import bmesh
    s.dress(kit, "Kit_PipeHanger_Band")
    for lv in (0, 1):
        lods, steps, r = str(lv), (26, 14, 8)[lv], .0516
        # Round the pipe from ear to ear, then up to the nut.
        arc = [(0., r * math.sin(a), -r * math.cos(a)) for a in (math.radians(-166. + 332. * k / steps) for k in range(steps + 1))]
        line = [(0., -.0068, .0790), (0., -.0076, .0660)] + [(0., y, z) for _, y, z in arc] + [(0., .0076, .0660), (0., .0068, .0790)]
        ribbon(Body(), line, .0125 if lv else .0122, .0018, Vector((1., 0., 0.))).made(kit, "band", STRAP, lods, wear=False)
        up = s.top(0.)
        rod = Body()
        turned(rod, up, [(.0046, .0760), (.0046, .3865)], (10, 8, 5)[lv])
        bmesh.ops.recalc_face_normals(rod.mesh, faces=rod.mesh.faces[:])
        if sum(f.normal.dot(Vector((f.calc_center_median().x, f.calc_center_median().y, 0.))) for f in rod.mesh.faces) < 0.: bmesh.ops.reverse_faces(rod.mesh, faces=rod.mesh.faces[:])
        rod.made(kit, "rod", STRAP, lods, wear=False)
        nut = Body()
        turned(nut, up, [(.0050, .0905), (.0078, .0900), (.0092, .0886), (.0092, .0806), (.0080, .0792), (.0050, .0788)] if lv == 0 else [(.0050, .0900), (.0092, .0886), (.0092, .0800), (.0050, .0788)], (16, 10, 6)[lv])
        bmesh.ops.recalc_face_normals(nut.mesh, faces=nut.mesh.faces[:])
        nut.made(kit, "swivel nut", STRAP, lods, wear=False)
        if lv == 0:
            # A few turns of thread look out below the nut.
            for k in range(5):
                ring = Body()
                turned(ring, up, [(.0046, .0700 + .0017 * k), (.0051, .0694 + .0017 * k), (.0046, .0688 + .0017 * k)], 10)
                bmesh.ops.recalc_face_normals(ring.mesh, faces=ring.mesh.faces[:])
                ring.made(kit, "thread", STRAP, lods, wear=False)
    reach(kit, "Kit_PipeHanger_Band", .0045)


# ---------------------------------------------------------------- the riser
RISER = .0571


def outwards(part):
    import bmesh
    mesh = bmesh.new()
    mesh.from_mesh(part.data)
    bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces[:])
    mesh.to_mesh(part.data)
    mesh.free()
    return part


def pipe(kit, name, at, length, radius, lv, lods, slot, grooves=True):
    """A pipe, closed at its ends, with the rolled groove of a grooved joint near each."""
    line = [(.0005, length), (radius - .0020, length), (radius, length - .0015)]
    if grooves and lv == 0: line += [(radius, length - .0120), (radius - .0021, length - .0130), (radius - .0021, length - .0200), (radius, length - .0215), (radius, .0215), (radius - .0021, .0200), (radius - .0021, .0130), (radius, .0120)]
    line += [(radius, .0015), (radius - .0020, 0.), (.0005, 0.)]
    if lv: line = [(.0005, length), (radius, length), (radius, 0.), (.0005, 0.)]
    body = Body()
    turned(body, at, line, (36, 18, 8)[lv])
    return outwards(body.made(kit, name, slot, lods, wear=False))


def build_RiserPipe_3m(kit):
    s.dress(kit, "Kit_RiserPipe_3m")
    for lv in (0, 1, 2):
        lods = str(lv)
        pipe(kit, "riser", s.top(0.), 3., RISER, lv, lods, RED)
        coupling(kit, lambda u, v, w=0.: Vector((v, u, 3. + w)), RISER, lv, lods)
    reach(kit, "Kit_RiserPipe_3m", .004)


def build_RiserPipe_Tee(kit):
    """A cast tee: swept crotches, thickened ends with their grooves, and a coupling at each."""
    import bmesh
    s.dress(kit, "Kit_RiserPipe_Tee")
    for lv in (0, 1, 2):
        lods, sides = str(lv), (36, 18, 8)[lv]
        run = lambda u, v, w=0.: Vector((u, w, v))
        line = [(.0005, .1522), (.0555, .1522), (.0571, .1507), (.0571, .1140), (.0555, .1125), (.0555, .1050), (.0600, .1030), (.0650, .0960), (.0654, .0860)]   # closed just inside the coupling
        line += [(r, -w) for r, w in line[::-1]]
        if lv: line = [(.0005, .1522), (.0571, .1522), (.0571, .1030), (.0654, .0900), (.0654, -.0900), (.0571, -.1030), (.0571, -.1522), (.0005, -.1522)]
        body = Body()
        turned(body, run, line, sides)
        outwards(body.made(kit, "tee run", RED, lods, wear=False))
        # The branch grows out of the run: its foot follows the run's round and swells into it.
        branch, rows = Body(), []
        steps = [(.0770, -.004), (.0720, .0012), (.0685, .0090), (.0662, .0200), (.0654, .0340), (.0654, None)] if lv == 0 else [(.0740, 0.), (.0662, .0200), (.0654, None)]
        for r, over in steps:
            row = []
            for k in range(sides):
                a = 2. * math.pi * k / sides
                x, y = r * math.cos(a), r * math.sin(a)
                z = .1000 if over is None else math.sqrt(max(.0654 ** 2 - min(abs(x), .0650) ** 2, 0.)) * (1. - .25 * (abs(x) > .060)) + over
                x = max(-.0648, min(.0648, x))             # it never leaves the round of the run
                row.append(branch.mesh.verts.new(Vector((x, y, min(z, .1000)))))
            rows.append(row)
        for r, z in ((.0650, .1040), (.0600, .1090), (.0571, .1110), (.0571, .1767), (.0005, .1772)) if lv == 0 else ((.0571, .1080), (.0571, .1772), (.0005, .1772)): rows.append([branch.mesh.verts.new(Vector((r * math.cos(2. * math.pi * k / sides), r * math.sin(2. * math.pi * k / sides), z))) for k in range(sides)])
        for a, b in zip(rows, rows[1:]):
            for i in range(sides): branch.mesh.faces.new((a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i]))
        outwards(branch.made(kit, "tee branch", RED, lods, wear=False))
        coupling(kit, lambda u, v, w=0.: Vector((v, u, .1550 + w)), RISER, lv, lods)
        for sign in (1., -1.): coupling(kit, lambda u, v, w=0., sign=sign: Vector((u, sign * .1300 + w, v)), RISER, lv, lods)
    reach(kit, "Kit_RiserPipe_Tee", .004)


def build_RiserClamp(kit):
    """Two bars bent round the pipe, drawn together by a bolt at each side; their ears lie on the steel."""
    s.dress(kit, "Kit_RiserClamp")
    import bmesh
    for lv in (0, 1, 2):
        lods, steps = str(lv), (14, 8, 4)[lv]
        for sign in (1., -1.):
            r, t = .0588 + .003, .006
            a0 = math.asin(min(.99, .0072 / r))
            arc = [(r * math.cos(a), sign * r * math.sin(a), .016) for a in (a0 + (math.pi - 2. * a0) * k / steps for k in range(steps + 1))]
            line = [(.1800, sign * .0072, .016), (.0720, sign * .0072, .016)] + arc + [(-.0720, sign * .0072, .016), (-.1800, sign * .0072, .016)]
            if lv < 2: line = bends(line[:3], .006, 2)[:-1] + arc + bends(line[-3:], .006, 2)[1:]
            ribbon(Body(), line, .0160, t, Vector((0., 0., 1.))).made(kit, "clamp", BLACK, lods, wear=False)
        if lv == 2: continue
        for x in (.0905, -.0905):
            at = lambda u, v, w=0., x=x: Vector((x + u, w, .016 + v))
            bolt = Body()
            turned(bolt, at, [(.0001, .0300), (.0043, .0296), (.0048, .0288), (.0048, -.0180)], (10, 6)[lv])
            for low, high in ((.0102, .0186), (-.0178, -.0102)):
                rows = [[bolt.mesh.verts.new(at(r * math.cos(math.pi * k / 3.), r * math.sin(math.pi * k / 3.), w)) for k in range(6)] for r, w in ((.0070, high), (.0083, high - .0008), (.0083, low))]
                for a, b in zip(rows, rows[1:]):
                    for i in range(6): bolt.mesh.faces.new((a[i], a[(i + 1) % 6], b[(i + 1) % 6], b[i]))
                bolt.mesh.faces.new(rows[0])
                bolt.mesh.faces.new(rows[-1])
            outwards(bolt.made(kit, "bolt", BLACK, lods, wear=False))
    reach(kit, "Kit_RiserClamp", .004)


def build_SprinklerHead_Upright(kit):
    """An upright head of brass: the wrench boss, a frame of two arms that meet at the nose, the bulb between seat and screw, and a deflector
    sawn into teeth."""
    import bmesh
    s.dress(kit, "Kit_SprinklerHead_Upright")
    BRASS = "Prop_Brass"
    up = s.top(0.)
    for lv in (0, 1):
        lods, n = str(lv), (20, 10, 6)[lv]
        boss = Body()
        turned(boss, up, [(.0090, .0100), (.0130, .0098), (.0150, .0080), (.0158, .0040), (.0158, -.0040)] if lv == 0 else [(.0090, .0100), (.0158, .0060), (.0158, -.0040)], n)
        outwards(boss.made(kit, "outlet", RED, lods, wear=False))
        body = Body()
        for r0, r1, low, high, k_ in ((.0098, .0110, .0100, .0172, 6),):
            rows = [[body.mesh.verts.new(up(r * math.cos(math.pi * k / 3.), r * math.sin(math.pi * k / 3.), w)) for k in range(6)] for r, w in ((r0, high), (r1, high - .0010), (r1, low))]
            for a, b in zip(rows, rows[1:]):
                for i in range(6): body.mesh.faces.new((a[i], a[(i + 1) % 6], b[(i + 1) % 6], b[i]))
            body.mesh.faces.new(rows[0])
        turned(body, up, [(.0001, .0200), (.0042, .0200), (.0060, .0182), (.0060, .0165)], n)
        turned(body, up, [(.0001, .0549), (.0024, .0547), (.0033, .0541), (.0036, .0505), (.0036, .0470), (.0020, .0452), (.0001, .0450)], n)
        outwards(body.made(kit, "body", BRASS, lods, wear=False))
        for sign in (1., -1.):
            line = bends([(sign * .0080, 0., .0168), (sign * .0116, 0., .0250), (sign * .0116, 0., .0360), (sign * .0030, 0., .0490)], .0055, (4, 2, 1)[lv])
            outwards(ribbon(Body(), line, .0021, .0028).made(kit, "frame", BRASS, lods, wear=False))
        glass = Body()
        turned(glass, up, [(.0008, .0450), (.0018, .0440), (.0024, .0415), (.0024, .0250), (.0018, .0222), (.0010, .0205)], (12, 8, 5)[lv])
        outwards(glass.made(kit, "bulb", RED, lods, wear=False))
        # The deflector: teeth bent down a little, every other one shorter.
        plate, teeth = Body(), 24
        if lv == 0:
            # A flat disc, held by the load screw through its middle; each tooth keeps its width.
            outline = []
            for k in range(teeth):
                a, half = 2. * math.pi * k / teeth, math.pi / teeth
                out = .0172 if k % 2 == 0 else .0156
                outline += [(.0112, a - half * .72, 0.), (out, a - half * .52, -.0011), (out, a + half * .52, -.0011), (.0112, a + half * .72, 0.)]
            for w, turn in ((.0541, 1), (.0532, -1)):
                outer = [plate.mesh.verts.new(up(r * math.cos(a), r * math.sin(a), w + d)) for r, a, d in outline]
                plate.mesh.faces.new([v for i, v in enumerate(outer) if i % 4 in (0, 3)][::turn])
                for i in range(0, len(outer), 4): plate.mesh.faces.new(outer[i:i + 4][::turn])
                if turn > 0: above = outer
                else:
                    for i in range(len(outline)):
                        j = (i + 1) % len(outline)
                        plate.mesh.faces.new((above[i], outer[i], outer[j], above[j]))
        else: turned(plate, up, [(.0001, .0541), (.0168, .0535), (.0168, .0529), (.0001, .0530)], n)
        part = plate.made(kit, "deflector", BRASS, lods, wear=False)
        if lv: outwards(part)
    reach(kit, "Kit_SprinklerHead_Upright", .002)


def build_CableTray_3m(kit):
    """A ladder tray: channels rolled from sheet with their lips turned in, rungs of strut pushed through and welded, and the cables of ten years,
    which never lie straight and are tied every metre or so."""
    import bmesh
    s.dress(kit, "Kit_CableTray_3m")
    BLACK_, GREY = "Prop_PlasticBlack", "Prop_PlasticGrey"
    for lv in (0, 1, 2):
        lods, luck = str(lv), random.Random(12)
        for sign in (1., -1.):
            # Web, two flanges turned inwards, a lip on each.
            line = [(.1315, .0100), (.1315, .0012), (.1330, 0.), (.1485, 0.), (.1500, .0015), (.1500, .0785), (.1485, .0800), (.1330, .0800), (.1315, .0788), (.1315, .0700)] if lv == 0 else [(.1315, 0.), (.1500, 0.), (.1500, .0800), (.1315, .0800)]
            rail, t = Body(), .0016
            back = []
            for k, (y, z) in enumerate(line):
                p, q = line[max(k - 1, 0)], line[min(k + 1, len(line) - 1)]
                d = math.hypot(q[0] - p[0], q[1] - p[1])
                back.append((y - (q[1] - p[1]) / d * t, z + (q[0] - p[0]) / d * t))
            outline = line + back[::-1]
            rows = [[rail.mesh.verts.new(Vector((x, sign * y, z))) for y, z in outline] for x in (0., 3.)]
            for i in range(len(outline)): rail.mesh.faces.new((rows[0][i], rows[0][(i + 1) % len(outline)], rows[1][(i + 1) % len(outline)], rows[1][i]))
            # Its ends stay open: the next tile's rail stands there.
            outwards(rail.made(kit, "side rail", STRAP, lods, wear=False))
        for k in range(13):
            x = .115 + .230 * k
            rung = Body()
            line = [(-.0120, .0145), (-.0120, .0040), (-.0105, .0025), (.0105, .0025), (.0120, .0040), (.0120, .0145), (.0070, .0145), (.0062, .0120), (-.0062, .0120), (-.0070, .0145)] if lv == 0 else [(-.0120, .0145), (-.0120, .0025), (.0120, .0025), (.0120, .0145)]
            rows = [[rung.mesh.verts.new(Vector((x + u, y, z))) for u, z in line] for y in (-.1485, .1485)]
            for i in range(len(line)): rung.mesh.faces.new((rows[0][i], rows[0][(i + 1) % len(line)], rows[1][(i + 1) % len(line)], rows[1][i]))
            outwards(rung.made(kit, "rung", STRAP, lods, wear=False))
        # The cables leave and enter each tile where Unity's do, so that one tile's join the next one's. They lie side by side and wander together.
        sway = lambda x: .0042 * math.sin(2. * math.pi * x / 3.) + .0026 * math.sin(6. * math.pi * x / 3.)
        for k, (y, r, slot) in enumerate(((-.0700, .0090, BLACK_), (-.0480, .0110, GREY), (-.0240, .0085, BLACK_), (.0020, .0120, BLACK_), (.0280, .0095, GREY), (.0520, .0080, BLACK_))):
            count = (13, 5, 2)[lv]
            points = [(3. * j / (count - 1), y + (sway(3. * j / (count - 1)) + luck.uniform(-.0008, .0008) if 0 < j < count - 1 else 0.), .0146 + r - (.0016 * (j % 2) if 0 < j < count - 1 else 0.)) for j in range(count)]
            s.cable(kit, "cable", slot, s.curve(points, 3) if lv == 0 else points, r, (10, 6, 4)[lv], lods)
        if lv == 0:
            for x in (.58, 1.50, 2.41):
                for y, wide in ((-.059, .0235), (.0150, .0245)):
                    loop = [(x + .002 * math.sin(3. * a), y + sway(x) + wide * math.cos(a), .0262 + .0135 * math.sin(a)) for a in (2. * math.pi * j / 14 for j in range(15))]
                    ribbon(Body(), loop, .0022, .0011, Vector((1., 0., 0.))).made(kit, "cable tie", BLACK_, lods, wear=False)
    reach(kit, "Kit_CableTray_3m", .004)


SLOPE = math.atan(1. / 8.)


def build_SprinklerMain_Slope8(kit):
    """Where the main follows a ramp: two stubs that meet in a coupling loose enough to take the bend."""
    s.dress(kit, "Kit_SprinklerMain_Slope8")
    def tilted(angle, sign):
        """Along an axis that falls by angle towards -y; sign turns it about."""
        c, k = math.cos(angle), math.sin(angle)
        return lambda u, v, w=0.: Vector((u, -k * v - sign * c * w, c * v - sign * k * w))
    for lv in (0, 1, 2):
        lods = str(lv)
        pipe(kit, "stub", tilted(0., -1.), .1400, RISER, lv, lods, RED, False)
        pipe(kit, "stub", tilted(SLOPE, 1.), .1400, RISER, lv, lods, RED, False)
        coupling(kit, tilted(SLOPE / 2., 1.), RISER, lv, lods)
    reach(kit, "Kit_SprinklerMain_Slope8", .004)


def build_RiserPipe_3m_Galv2(kit):
    """Two inch galvanised pipe with a screwed coupling: the coupling's beaded ends, and the threads that did not go in."""
    s.dress(kit, "Kit_RiserPipe_3m_Galv2")
    up, r = s.top(0.), .0301
    for lv in (0, 1, 2):
        lods, n = str(lv), (26, 14, 8)[lv]
        body = Body()
        line = [(.0005, 3.0), (r, 3.0), (r, .0015), (r - .0020, 0.), (.0005, 0.)]
        if lv == 0:
            thread = []
            for k in range(6): thread += [(r - .0002, 2.9760 - .0022 * k), (r - .0014, 2.9749 - .0022 * k)]
            line = [(.0005, 3.0), (r, 3.0), (r, 2.9765)] + thread + [(r, 2.9620), (r, .0015), (r - .0020, 0.), (.0005, 0.)]
        turned(body, up, line, n)
        outwards(body.made(kit, "pipe", STRAP, lods, wear=False))
        ring = Body()
        line = [(r, 3.0222), (.0352, 3.0222), (.0365, 3.0205), (.0365, 3.0160), (.0354, 3.0145), (.0354, 2.9855), (.0365, 2.9840), (.0365, 2.9795), (.0352, 2.9778), (r, 2.9778)] if lv == 0 else [(r, 3.0222), (.0362, 3.0210), (.0362, 2.9790), (r, 2.9778)]
        turned(ring, up, line, n)
        outwards(ring.made(kit, "coupling", STRAP, lods, wear=False))
    reach(kit, "Kit_RiserPipe_3m_Galv2", .003)
