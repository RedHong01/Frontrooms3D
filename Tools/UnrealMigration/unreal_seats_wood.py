"""The wooden seats of the hall for the Unreal build only: the kitchen bar stool of the 1970s and the oak ladder-back that hotels bought by the
hundred about 1985. Seats are glued up from boards, each with a grain of its own; legs are turned, with beads and cuts; tenons go through and are
wedged; the foot ring is one bent strip that laps over itself and is held by screws.

Unity's sizes, collision, anchors, stands and heaps stay (Tools/Blender/frontrooms_kit/assets/{bar_stool,ladder_chair}.py).
Blender axes: a person sits facing -y, z up, the origin on the floor.
"""
import math

import bmesh
from mathutils import Vector

import _seating_grain as grain
import kitlib
import unreal_shapes as s
from unreal_seats_cloth import Skin, bolt, bowed, even, from_rim, inward, net, rough, solid, towards, use
from unreal_shapes import tell
from unreal_wear import REACH, own, worn

MODELS = {"bar_stool": ("Kit_BarStool", "ABC"), "ladder_chair": ("Kit_LadderChair", "AB")}
SMOOTH_ANGLE, REFINE = 47., False


def turning(kit, name, slot, a, b, profile, sides, lods, out=(0., 1., 0.), offset=(0., 0.), number=None, close=(True, True), level=False, oval=0.):
    """A piece from the lathe between two points: profile (radius, part of the way, what the years did: + rubbed, - dirt kept, 0)."""
    a, b = Vector(a), Vector(b)
    at, length, skin, rows = towards(a, b - a, Vector(out)), (b - a).length, Skin(), []
    for r, t, *mark in profile:
        mark = mark[0] if mark else 0
        wear = (.0006, REACH) if mark > 0 else (REACH, .0002) if mark < 0 else (REACH, REACH)
        if r < 1e-5:
            rows.append([skin.point(at @ Vector((0., 0., t * length)), *wear)] * sides)
            continue
        rows.append([skin.point(at @ Vector((r * math.cos(q), r * (1. - oval) * math.sin(q), t * length)), *wear) for q in (2. * math.pi * k / sides for k in range(sides))])
    if level:
        way = (b - a).normalized()
        for v in rows[0]: v.co -= way * ((v.co.z - a.z) / way.z)
    for lower, upper in zip(rows, rows[1:]): skin.band(lower, upper)
    if close[0] and profile[0][0] > 1e-5: skin.face(*rows[0][::-1])
    if close[1] and profile[-1][0] > 1e-5: skin.face(*rows[-1])
    obj = skin.made(kit, name, slot, lods, number=number)
    grain.axial(obj, a, b, out)
    obj["fr_uv_offset"] = offset
    return obj


def boards(kit, name, slot, skin, cuts, way, lods, along, number=0):
    """A seat as it was glued up: one body, cut across way at every one of cuts, each board with its own place in the veneer."""
    edges = [None] + list(cuts) + [None]
    axis = Vector(way)
    for k, (low, high) in enumerate(zip(edges, edges[1:])):
        mesh = skin.mesh.copy()
        for at, sign in ((low, -1.), (high, 1.)):
            if at is None: continue
            bmesh.ops.bisect_plane(mesh, geom=mesh.verts[:] + mesh.edges[:] + mesh.faces[:], dist=1e-6, plane_co=axis * at, plane_no=axis * sign, clear_outer=True)
        obj = tell(kit._new_object(name, mesh, slot, "metres", "xz"), lods, None, own(name, number * 9 + k), False)
        obj["fr_grain"] = along
        obj["fr_uv_offset"] = (.173 * k + .31 * number, .41 * k + .17 * number)
    skin.mesh.free()


def screw(kit, at, axis, size, lods, slot="Prop_Brass"):
    """A wood screw's head with its slot."""
    m = towards(at, axis, (.3, .2, .9))
    n, body = 10, bmesh.new()
    rim = [body.verts.new(m @ Vector((size * math.cos(q), size * math.sin(q), .0))) for q in (2. * math.pi * k / n for k in range(n))]
    top = [body.verts.new(m @ Vector((size * .84 * math.cos(q), size * .84 * math.sin(q), size * .34))) for q in (2. * math.pi * k / n for k in range(n))]
    for i in range(n): body.faces.new((rim[i], rim[(i + 1) % n], top[(i + 1) % n], top[i]))
    for half in (top[:n // 2 + 1], top[n // 2:] + top[:1]):
        mid = body.verts.new(sum((v.co for v in half), Vector()) / len(half))
        for a, b in zip(half, half[1:]): body.faces.new((a, b, mid))
        body.faces.new((half[-1], half[0], mid))
    return tell(kit._new_object("screw", body, slot, "metres", "xz"), lods, None, None, False)


# ---------------------------------------------------------------- the bar stool
SEAT = .1895
FOOT, HEAD, UNDER, GLIDE = .280, .122, .718, .005


def stool(kit, form):
    grain.install(kit)
    use(kit)
    for name, look in (("Prop_Chrome", ((.8, .8, .8), .12)), ("Prop_Brass", ((.7, .52, .25), .3)), ("Prop_Label", ((.8, .8, .75), .6))): kitlib.register_slot(name, *look)
    data = s.dress(kit, "Kit_BarStool")
    wood = worn("Prop_WoodWalnut")
    shift = "ABC".index(form)
    def leg_at(q, z):
        r = FOOT + (HEAD - FOOT) * (z - GLIDE) / (UNDER - GLIDE)
        return Vector((r * math.cos(q), r * math.sin(q), z))
    for lv in (0, 1):
        lods, n = str(lv), (64, 32)[lv]
        # The seat: five boards, a round edge, a hollow with its deepest place behind the middle, a chamfer and the saw's flat below.
        skin = Skin()
        under = [(SEAT - .046, .7180, 0.), (SEAT - .010, .7196, .0), (SEAT - .0030, .7235, .001), (SEAT, .7300, REACH), (SEAT, .7420, REACH), (SEAT - .0022, .7500, .0016), (SEAT - .0075, .7565, .0006), (SEAT - .0160, .7594, .0006)]
        if lv: under = [under[0], under[2], under[4], under[6], under[7]]
        rows = [[skin.point((r * math.cos(q), r * math.sin(q), z), o if o else REACH) for q in (2. * math.pi * k / n for k in range(n))] for r, z, o in under]
        for r in ((.150, .128, .100, .068, .034), (.120, .060))[lv]:
            row = []
            for q in (2. * math.pi * k / n for k in range(n)):
                x, y = r * math.cos(q), r * math.sin(q)
                row.append(skin.point((x, y, .7592 - .0098 * (1. - (min(1., math.hypot(x, y - .008) / .172)) ** 2.4) + (.0005 * rough(x, y, 20., shift) if lv == 0 else 0.)), REACH if r < .14 else .0045))
            rows.append(row)
        for a, b in zip(rows, rows[1:]): skin.band(a, b)
        for row, turn in ((rows[0], True), (rows[-1], False)):
            mid = skin.point((0., 0., .7180 if turn else .7496))
            for i in range(n): skin.face(*((row[(i + 1) % n], row[i], mid) if turn else (row[i], row[(i + 1) % n], mid)))
        boards(kit, "seat", wood, skin, (-.121, -.046, .038, .114), (1., 0., 0.), lods, "y", shift)
        for k in range(4):
            q = math.radians(45. + 90. * k)
            out = Vector((math.cos(q), math.sin(q), 0.))
            foot, head = leg_at(q, GLIDE), leg_at(q, UNDER + .004)
            bead = lambda r, t, h: [(r - .0032, t - h * 1.25, -1), (r - .0012, t - h * .9), (r, t - h * .35, 1), (r, t + h * .35, 1), (r - .0012, t + h * .9), (r - .0032, t + h * 1.25, -1)]
            line = [(.0150, 0., 1), (.0162, .012), (.0180, .10), (.0205, .24), (.0208, .300), (.0200, .336)] + bead(.0236, .352, .0062) + [(.0210, .366), (.0243, .380, 1), (.0243, .396, 1), (.0205, .410, -1)] + [(.0222, .46), (.0238, .58), (.0240, .70), (.0226, .77), (.0196, .800)] \
                + bead(.0214, .815, .0055) + [(.0192, .832, -1), (.0212, .870), (.0226, .925), (.0210, .962), (.0176, .985), (.0172, 1.)]
            if lv: line = [(.0155, 0.), (.0206, .27), (.0200, .336), (.0236, .352), (.0200, .366), (.0243, .388), (.0205, .410), (.0240, .66), (.0192, .800), (.0214, .815), (.0192, .832), (.0226, .925), (.0174, 1.)]
            turning(kit, "leg", wood, foot, head, line, (18, 10)[lv], lods, -out, (.13 * k + .4 * shift, .29 * k), own("leg", k + 5 * shift), (True, False), True)
            if lv == 0:
                # The tenon comes out on top, its edge broken, split by a wedge that was driven in and rubbed pale.
                top, size, side = leg_at(q, .7590), .0138, Vector((-out.y, out.x, 0.))
                face = lambda p, up: Vector((p.x, p.y, .7592 - .0098 * (1. - (min(1., math.hypot(p.x, p.y - .008) / .172)) ** 2.4) + up))
                arc = [math.radians(-87. + 174. * j / 7.) for j in range(8)]
                wedge = [(-.0126, -.0011), (.0126, -.0013), (.0126, .0013), (-.0126, .0011)]
                for sign in (-1, 0, 1):
                    half = Skin()
                    if sign: rows = [[half.point(face(top + out * math.sin(w) * r + side * sign * (math.cos(w) * r + gap), up), edge, .0008) for w in arc] for r, gap, up, edge in ((size, .0010, -.0020, REACH), (size, .0010, .0000, .0010), (size - .0008, .0010, .0005, .0010), (size - .0022, .0010, .0005, REACH))]
                    else: rows = [[half.point(face(top + out * a + side * b, up), .0002, REACH) for a, b in wedge] for up in (-.0020, .0006)]
                    for a, b in zip(rows, rows[1:]): half.band(a, b)
                    half.face(*rows[-1])
                    obj = half.made(kit, "tenon", wood, lods, number=own("tenon", k + 9 * (sign == 0)), solid=True)
                    obj["fr_grain"] = "x" if sign else "y"
                    obj["fr_uv_offset"] = (.07 * k + .3 * (sign == 0), .9)
            if not (form == "B" and k == 2):
                glide = [(.0118, 0.), (.0132, .0008), (.0140, .0030), (.0140, .0056)] if lv == 0 else [(.0125, 0.), (.0140, .0056)]
                mesh = bmesh.new()
                rings = [[mesh.verts.new((foot.x + r * math.cos(w), foot.y + r * math.sin(w), z)) for w in (2. * math.pi * j / (14, 7)[lv] for j in range((14, 7)[lv]))] for r, z in glide]
                for a, b in zip(rings, rings[1:]):
                    for i in range(len(a)): mesh.faces.new((a[i], a[(i + 1) % len(a)], b[(i + 1) % len(a)], b[i]))
                mesh.faces.new(rings[0][::-1])
                tell(kit._new_object("glide", mesh, "Prop_Chrome", "metres", "xz"), lods, wear=False)
        # The ring: a strip bent in steam, lapped at the back, rubbed bare on top where shoes stood.
        z0, hh, hw = .2800, .0132, .0085
        rc = leg_at(math.radians(45.), z0).xy.length + .0243 + hw - .0042
        rc = min(rc, .2575 - hw)
        section = [(hw * .55, -hh, 0), (hw * .9, -hh * .86, 0), (hw, -hh * .55, 0), (hw, hh * .55, 0), (hw * .9, hh * .86, 1), (hw * .55, hh, 1), (-hw * .55, hh, 1), (-hw * .9, hh * .86, 1), (-hw, hh * .55, 0), (-hw, -hh * .55, 0), (-hw * .9, -hh * .86, 0), (-hw * .55, -hh, 0)]
        if lv: section = [section[i] for i in (0, 2, 3, 5, 6, 8, 9, 11)]
        hoop, rows, m = Skin(), [], (56, 24)[lv]
        for k in range(m):
            w = 2. * math.pi * k / m
            rows.append([])
            for u, v, top in section:
                trod = .0016 * max(0., rough(math.cos(w), math.sin(w), 2.6, 3. + shift)) if top and lv == 0 else 0.
                r = rc + u
                rows[-1].append(hoop.point((r * math.cos(w), r * math.sin(w), z0 + v - trod), (.0002 if top else REACH) if u < hw * .95 else .0030, REACH))
        for a, b in zip(rows, rows[1:] + rows[:1]): hoop.band(a, b)
        ring = hoop.made(kit, "foot ring", wood, lods, number=own("ring", shift), solid=True)
        grain.ring(ring, rc)
        ring["fr_uv_offset"] = (.2 * shift, 0.)
        if lv == 0:
            for k in range(4):
                w = math.radians(45. + 90. * k)
                screw(kit, ((rc + hw - .0004) * math.cos(w), (rc + hw - .0004) * math.sin(w), z0), (math.cos(w), math.sin(w), 0.), .0046, lods)
            # The lap of the strip at the back: a slanting line and two pins.
            lap = Skin()
            a = [math.radians(90. - 5.), math.radians(90. - 1.5)]
            line = [(a[0], -hh * .6), (a[1], hh * .6)]
            pts = [Vector(((rc + hw + .0001) * math.cos(w), (rc + hw + .0001) * math.sin(w), z0 + v)) for w, v in line]
            d = Vector((0., 0., .0006))
            lap.face(lap.point(pts[0] - d, REACH, 0.), lap.point(pts[1] - d, REACH, 0.), lap.point(pts[1] + d, REACH, 0.), lap.point(pts[0] + d, REACH, 0.))
            made = lap.made(kit, "lap", wood, lods)
            bm = bmesh.new(); bm.from_mesh(made.data); bm.normal_update()
            for face in bm.faces:
                if face.normal.y < 0.: face.normal_flip()
            bm.to_mesh(made.data); bm.free()
            for w in (82., 95.): screw(kit, ((rc + hw - .0004) * math.cos(math.radians(w)), (rc + hw - .0004) * math.sin(math.radians(w)), z0), (math.cos(math.radians(w)), math.sin(math.radians(w)), 0.), .0030, lods)
        label = kit.quad(.07, .045, (0., 0., 0.), "Prop_Label", facing="+z", name="maker label", uv_rect=kit.atlas_cell(11, 4, 4))
        kit._place(label, (0., -.03, UNDER - .0006), (180, 0, (0, 14, -9)[shift]))
        tell(label, lods, wear=False)
    for part in kit.parts: part["fr_stands"] = True
    s.fits(kit, data)


# ---------------------------------------------------------------- the ladder-back
RAKE = math.radians(7.)
FX, FY, RX, RY, RY_FLOOR = .190, -.183, .182, .200, .214
LOW, HIGH, TOP = .335, .425, .965


def rear(z):
    if z <= LOW: return RY_FLOOR + (RY - RY_FLOOR) * z / LOW
    return RY if z <= HIGH else RY + (z - HIGH) * math.tan(RAKE)


def board(kit, name, slot, size, at, lods, grain_=None, edge=.0022, turn=0., offset=(0., 0.), lv=0, number=None):
    """A planed piece with its edges broken; from afar with plain edges, which stay flat where one narrow bevel would look round."""
    obj = kit.box(size, at, slot, bevel=(edge, 0.)[lv], segments=(2, 0)[lv], rot=(0, 0, turn), name=name)
    if grain_: obj["fr_grain"] = grain_
    obj["fr_uv_offset"] = offset
    return tell(obj, lods, None, number, lv == 0)


def ladder(kit, form):
    grain.install(kit)
    use(kit)
    kitlib.register_slot("Prop_Brass", (.7, .52, .25), .3)
    data = s.dress(kit, "Kit_LadderChair")
    oak, shift = worn("Prop_WoodOak"), "AB".index(form)
    for lv in (0, 1):
        lods, n = str(lv), (16, 8)[lv]
        cut = lambda *line: [p for p in line if lv == 0 or len(p) < 4]
        foot = cut((.0135, 0.), (.0152, .012, 1), (.0156, .10, 0, 0), (.0186, .345), (.0168, .358, -1, 0), (.0196, .368, 1, 0), (.0208, .385, 1), (.0208, .428, 1, 0), (.0196, .440, 1), (.0166, .452, -1, 0), (.0182, .470, 0, 0), (.0198, .66, 0, 0), (.0196, .860),
                   (.0172, .874, -1, 0), (.0206, .890, 1), (.0206, .912, 1, 0), (.0172, .930, -1), (.0178, .960, 0, 0), (.0205, .985, 1), (.0205, 1.))
        foot = [p[:3] for p in foot]
        for sign in (-1, 1):
            k = (sign + 1) // 2 + 2 * shift
            turning(kit, "front leg", oak, (sign * FX, FY, 0.), (sign * FX, FY, LOW + .002), foot, n, lods, (-sign, .4, 0.), (.21 * k, .1), own("front leg", k), (True, False))
            turning(kit, "rear leg", oak, (sign * RX, RY_FLOOR, .0006), (sign * RX, RY, LOW + .003), foot, n, lods, (-sign, .4, 0.), (.21 * k + .5, .6), own("rear leg", k), (True, False), True)
            # The square part of the blank, left for the rails' tenons.
            board(kit, "front block", oak, (.0415, .0415, .0800), (sign * FX, FY, .3750), lods, "z", .0028, 0., (.21 * k, .1), lv, own("front leg", k))
            board(kit, "rear block", oak, (.0415, .0415, .0900), (sign * RX, RY, .3800), lods, "z", .0028, 0., (.21 * k + .5, .6), lv, own("rear leg", k))
            head = Vector((sign * RX, rear(TOP), TOP))
            post = [p[:3] for p in cut((.0205, 0.), (.0205, .014, 1, 0), (.0172, .030, -1, 0), (.0190, .060), (.0192, .40, 0, 0), (.0178, .858), (.0160, .872, -1, 0), (.0200, .886, 1), (.0200, .900, 1, 0), (.0150, .918, -1), (.0118, .930, -1, 0), (.0150, .940), (.0190, .962, 1, 0), (.0188, .972), (.0150, .986, 0, 0), (.0090, .9955, 1), (.0035, .9985, 1, 0), (0., 1.))]
            turning(kit, "back post", oak, (sign * RX, RY, HIGH - .001), head, post, n, lods, (-sign, .4, 0.), (.21 * k + .5, .1), own("rear leg", k), (False, True))
            if lv == 0:
                # Pegs hold the slats in the posts.
                for z in (.548, .856):
                    way = Vector((sign * .55, math.cos(RAKE) * .84, 0.)).normalized()
                    bolt(kit, "peg", oak, Vector((sign * RX, rear(z), z)) + way * .0178, way, .0034, lods, False, .0014)
        # Rails, with an arch below the front one.
        front, back_y = FY - .018 + .010, RY + .004
        arch = [(-.170 + .340 * i / 12., .345 + .016 * math.sin(math.pi * max(0., min(1., (i - 1.) / 10.)))) for i in range(13)]
        obj = kit.extrude([(.170, .4175), (-.170, .4175)] + arch, .0200, (0., front, 0.), oak, plane="xz", bevel=.0018, segments=1, name="front rail")
        obj["fr_grain"], obj["fr_uv_offset"] = "x", (.31, .12 + .3 * shift)
        tell(obj, lods, None, None, lv == 0)
        for sign in (-1, 1):
            a, b = Vector((sign * (FX - .008), FY)), Vector((sign * (RX - .008), RY))
            turn, mid = math.degrees(math.atan2(-(b - a).x, (b - a).y)), (a + b) / 2.
            board(kit, "side rail", oak, (.0195, (b - a).length - .034, .0720), (mid.x, mid.y, .3815), lods, "y", .0018, turn, (.17 * sign, .41), lv)
        board(kit, "back rail", oak, (2. * RX - .030, .0195, .0640), (0., back_y, .3875), lods, "x", .0018, 0., (.07, .53), lv)
        # Blocks in the corners below the seat, glued and screwed.
        for sx in (-1, 1):
            for sy in (-1, 1):
                x, y = sx * ((FX if sy < 0 else RX) - .0175), FY + .0030 if sy < 0 else RY - .0060
                tri = [Vector((x, y)), Vector((x - sx * .066, y)), Vector((x - sx * .0035 * sy * -1. - sx * .002, y - sy * .066))]
                obj = solid(kit, "corner block", oak, [[Vector((p.x, p.y, z)) for p in tri] for z in (.3740, .4130)], lods, None, own("block", sx + 2 * sy), lv == 0)
                obj["fr_grain"], obj["fr_uv_offset"] = "x", (.4 * sx, .3 * sy)
                if lv == 0:
                    mid = (tri[1] + tri[2]) / 2.
                    way = Vector((mid.x - x, mid.y - y, 0.)).normalized()
                    screw(kit, Vector((mid.x, mid.y, .3930)), way, .0040, lods)
        # The seat: four boards glued edge to edge, hollowed for the sitter, round along the front.
        cells = (14, 6)[lv]
        line = even(bowed(.444, .412, .408, (.032, .028, .028, .032), (.0035, .002, 0.)), 4 * cells)
        skin, mid_y = Skin(), -.0085
        put = lambda p, z: (p.x, p.y + mid_y, z)
        rows = [[skin.point(put(p, z), *wear) for p in inward(line, d)] for d, z, wear in
                (((.0060, .4145, (REACH, REACH)), (.0015, .4155, (.001, REACH)), (0., .4185, (.0016, REACH)), (0., .4330, (REACH, REACH)), (.0016, .4415, (.0012, REACH)), (.0060, .4470, (.0004, REACH)), (.0125, .4488, (.0016, REACH))) if lv == 0 else
                 ((.0040, .4145, (REACH, REACH)), (0., .4185, (REACH, REACH)), (0., .4370, (REACH, REACH)), (.0080, .4480, (.0010, REACH))))]
        def face(p):
            u, v = p
            hollow = .0060 * (math.exp(-((abs(u) - .075) / .070) ** 2 - ((v - .035) / .105) ** 2)) + .0015 * math.exp(-(u / .15) ** 2 - ((v + .06) / .12) ** 2)
            return .4490 - hollow * min(1., from_rim(Vector(p), line) / .05)
        rows += [[skin.point(put(p, face(p))) for p in inward(line, d)] for d in ((.016,) if lv == 0 else ())]
        for a, b in zip(rows, rows[1:]): skin.band(a, b)
        last, grid = inward(line, .016 if lv == 0 else .0080), []
        for j, row in enumerate(net(last, cells)):
            grid.append([rows[-1][i if j == 0 else cells + j if i == cells else 2 * cells + (cells - i) if j == cells else (4 * cells - j) % (4 * cells)] if j in (0, cells) or i in (0, cells) else skin.point(put(p, face(p))) for i, p in enumerate(row)])
        for a, b in zip(grid, grid[1:]): skin.band(a, b, closed=False)
        skin.face(*rows[0][::-1])
        boards(kit, "seat", oak, skin, ((-.118, -.012, .088), (-.096, .004, .101))[shift], (0., 1., 0.), lods, "x", 7 + shift)
        # Rungs: the front one turned, the others swelled.
        plain = [p[:3] for p in cut((.0088, 0., -1), (.0100, .04, 0, 0), (.0122, .30, 0, 0), (.0128, .5), (.0122, .70, 0, 0), (.0100, .96, 0, 0), (.0088, 1., -1))]
        half = [(.0084, 0., -1), (.0096, .05), (.0122, .20), (.0126, .262), (.0098, .276, -1), (.0130, .290, 1), (.0098, .304, -1), (.0104, .335), (.0150, .430), (.0162, .480)]
        fancy = half + [(r, 1. - t, *m) for r, t, *m in half[::-1]]
        if lv: fancy = [(.0084, 0.), (.0126, .25), (.0100, .31), (.0162, .5), (.0100, .69), (.0126, .75), (.0084, 1.)]
        m = (12, 6)[lv]
        for sign in (-1, 1): turning(kit, "side rung", oak, (sign * FX, FY + .010, .125), (sign * RX, rear(.125) - .010, .125), plain, m, lods, (0., 0., -1.), (.23 * sign, .1), own("rung", sign), (False, False))
        turning(kit, "front rung", oak, (-FX + .017, FY, .170), (FX - .017, FY, .170), fancy, m, lods, (0., 1., 0.), (.05, .33), own("rung", 2), (False, False))
        turning(kit, "back rung", oak, (-RX + .017, rear(.170), .170), (RX - .017, rear(.170), .170), plain, m, lods, (0., -1., 0.), (.29, .61), own("rung", 3), (False, False))
        # Slats, bent, the top one with an arched edge; their upper edges are where hands go.
        for i, (zc, h) in enumerate(((.545, .050), (.645, .054), (.745, .058), (.852, .068))):
            crest, count, rings = i == 3, (13, 6)[lv], []
            for k in range(count + 1):
                x = (-1. + 2. * k / count) * (RX - .008)
                f = 1. - (x / RX) ** 2
                up, mid = Vector((0., math.sin(RAKE), math.cos(RAKE))), Vector((x, rear(zc) + .020 * f, zc))
                ahead = Vector((1., -.040 * x / RX ** 2, 0.)).normalized()
                off = ahead.cross(up).normalized()
                t, lo, hi = .0060, -h / 2. + (.004 * f if not crest else 0.), h / 2. + (.0140 if crest else .0045) * f
                shape = ((t, lo + .004), (t, hi - .004), (t * .72, hi - .0012), (t * .3, hi), (-t * .3, hi), (-t * .72, hi - .0012), (-t, hi - .004), (-t, lo + .004), (-t * .6, lo), (t * .6, lo)) if lv == 0 else ((t, lo), (t, hi), (-t, hi), (-t, lo))
                rings.append([mid + off * a + up * b for a, b in shape])
            slat = Skin()
            rows = [[slat.point(p, .0006 if lv == 0 and 2 <= j <= 5 else REACH) for j, p in enumerate(ring)] for ring in rings]
            for a, b in zip(rows, rows[1:]): slat.band(a, b)
            obj = slat.made(kit, "back slat", oak, lods, number=own("slat", i + 4 * shift), solid=False)
            bm = bmesh.new(); bm.from_mesh(obj.data); bm.normal_update()
            if sum(f.normal.dot(Vector((0., math.cos(RAKE), -math.sin(RAKE)))) * (1. if f.calc_center_median().y > rear(zc) + .020 * (1. - (f.calc_center_median().x / RX) ** 2) else -1.) for f in bm.faces) < 0.:
                bmesh.ops.reverse_faces(bm, faces=bm.faces[:])
            bm.to_mesh(obj.data); bm.free()
            obj["fr_grain"], obj["fr_uv_offset"] = "x", (.11 * i + .4 * shift, .37 * i)
    for part in kit.parts: part["fr_stands"] = True
    s.fits(kit, data)


def build_BarStool(kit): stool(kit, "A")
def build_BarStool__B(kit): stool(kit, "B")
def build_BarStool__C(kit): stool(kit, "C")
def build_LadderChair(kit): ladder(kit, "A")
def build_LadderChair__B(kit): ladder(kit, "B")
