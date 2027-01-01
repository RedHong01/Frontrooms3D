"""What stands in the receiving bay, for the Unreal build only: a shop desk of sheet steel with a sloping lid, as foremen stood at from the
fifties to the nineties, and the partition of woven wire that closes off a store.

Unity's sizes, stands, sockets and collision stay (Tools/Blender/frontrooms_kit/assets/{_struct_dock,_struct_run}.py). Blender axes: -y is
the front, z up, the origin on the floor.
"""
import copy
import json
import math

import bmesh
import bpy
from mathutils import Vector

import kitlib
import unreal_shapes as s
from unreal_shapes import Body, block, rounded, tell
from unreal_storage import along, bar, settle
from unreal_storage_files import Stuck, register
from unreal_storage_rooms import head, tube
from unreal_wear import TOUCHED, use, worn

MODELS = {"structures_receiving_desk": ("Kit_ReceivingDesk", "A"), "structures_wire_cage_panel1520": ("Kit_WireCagePartition_Panel1520", "A"), "structures_wire_cage_panel760": ("Kit_WireCagePartition_Panel760", "A"),
          "structures_wire_cage_post": ("Kit_WireCagePartition_Post", "A"), "structures_wire_cage_door": ("Kit_WireCagePartition_Door", "A")}
SMOOTH_ANGLE, REFINE = 32.0, False


def build_ReceivingDesk(kit):
    register()
    use(kit)
    data = s.dress(kit, "Kit_ReceivingDesk")
    steel, black, chrome = worn("Prop_SteelPutty"), worn("Prop_PlasticBlack"), worn("Prop_SteelBlack")
    hw, hd, low, zf, zb, ledge, yl = .381, .305, .860, .9880, 1.0880, 1.1200, .2050
    for lv in (0, 1, 2):
        lods = str(lv)
        # The box: two ends cut to the slope, a front and a back folded round them, a bottom let in.
        rest = ledge - (.0110 if lv < 2 else .0016)             # the ledge with its trough lies on it
        profile = [(-hd, low), (-hd, zf), (yl, zb), (yl, rest), (hd, rest), (hd, low)]
        centre = (0., (low + ledge) / 2.)
        smaller = lambda k: [(centre[0] + (y - centre[0]) * k, centre[1] + (z - centre[1]) * k) for y, z in profile]
        rings = [[(x, y, z) for y, z in smaller(k)] for x, k in (((-hw, .994), (-hw + .0014, 1.), (hw - .0014, 1.), (hw, .994)) if lv < 2 else ((-hw, 1.), (hw, 1.)))]
        bar(kit, "desk box", steel, rings, lods)
        if lv == 0:
            for sx in (-1., 1.):
                # The seam where front and end were lapped, with its spot welds.
                plane = (s.right if sx > 0. else s.left)(sx * hw)
                Body().fill(rounded(.0009, zf - low - .006, .0004, 1, (-sx * (hd - .0160), (zf + low) / 2.)), [], plane, .0002).made(kit, "seam", chrome, lods, wear=False)
        # The lid: a pan of its own on a long hinge, its front edge rolled, a strip along it that stops what would slide off.
        slope = math.atan2(zb - zf, yl + hd)
        c, t = math.cos(slope), math.sin(slope)
        long = math.hypot(yl + hd, zb - zf)
        o = Vector((0., -hd - .0060, zf - .0010))
        lid = lambda u, v, w=0.: o + Vector((u, c * v - t * w, t * v + c * w))
        block(kit, "lid", steel, lid, (2. * hw + .0076, long - .0020, .0190), .0060, (.0036, .0026, .0010)[lv], lv, lods, (0., long / 2. + .0020), 0.)
        Body().fill(rounded(2. * hw + .0076, long - .0020, .0010, 1, (0., long / 2. + .0020)), [], lambda u, v, w=0.: lid(u, v, -w)).made(kit, "lid underside", steel, lods, wear=False)
        if lv < 2:
            strip = [(.0200, .0190), (.0200, .0360), (.0206, .0376), (.0222, .0382), (.0238, .0376), (.0242, .0360), (.0224, .0356), (.0220, .0206), (.0400, .0204), (.0400, .0190)] if lv == 0 else [(.0200, .0190), (.0200, .0380), (.0240, .0380), (.0225, .0200), (.0400, .0190)]
            bar(kit, "book ledge", steel, [[lid(x, v, w) for v, w in strip] for x in (-hw + .0300, hw - .0300)], lods, TOUCHED)
            if lv == 0:
                for x in (-.280, 0., .280): head(kit, "ledge screw", steel, lambda u, v, w=0., x=x: lid(x + u, .0320 + v, .0204 + w), (0., 0.), .0038, .0020, lods, 8)
            count = 22 if lv == 0 else 5
            span = (2. * hw - .020) / count
            at = lid(0., long - .0005, .0155)
            for k in range(count):
                x = -hw + .010 + k * span
                tube(kit, "piano hinge", steel, [Vector((x + .0004, at.y, at.z)), Vector((x + span - .0004, at.y, at.z))], .0042, 7 if lv == 0 else 5, lods)
            # A trough for pencils in the flat ledge behind.
            up = s.top(ledge, 0., (yl + hd) / 2. + .002)
            hole = lambda d: rounded(2. * hw - .100 + 2. * d, .0300 + 2. * d, .0060 + d, (3, 1)[lv])
            outline = lambda d: rounded(2. * hw - .0008 - 2. * d, hd - yl - .0060 - 2. * d, max(.0020 - d, .0004), 1)
            top = Body().rings([[up(u, v, w) for u, v in outline(i)] for i, w in ((.0012, 0.), (.0003, -.0006), (0., -.0016), (0., -.0114))])
            top.rings([[up(u, v, w) for u, v in hole(i)] for i, w in ((.0012, 0.), (.0003, -.0006), (0., -.0030), (-.0060, -.0100))], inward=True)
            top.fill(lambda d: outline(.0012 + d), [lambda d: hole(.0012 + d)], up)
            top.fill(hole(-.0060), [], up, -.0100)
            top.made(kit, "ledge", steel, lods)
            # Hasp and staple: a strap on its own hinge, slotted, over a loop that is riveted on.
            f = s.front(-hd - .0010)
            strap = lambda d: rounded(.0300 - 2. * d, .0640 - 2. * d, .0090 - d, (4, 1)[lv], (0., zf - .0340))
            slot = lambda d: rounded(.0200 + 2. * d, .0060 + 2. * d, .0028 + d, (3, 1)[lv], (0., zf - .0530))
            hasp = Body().rings([[f(u, v, w) for u, v in strap(i)] for i, w in ((.0006, .0046), (0., .0040), (0., .0024))]).rings([[f(u, v, w) for u, v in slot(i)] for i, w in ((.0004, .0046), (0., .0040), (0., .0020))], inward=True)
            hasp.fill(lambda d: strap(.0006 + d), [lambda d: slot(.0004 + d)], f, .0046)
            hasp.made(kit, "hasp", steel, lods, TOUCHED)
            tube(kit, "hasp hinge", steel, [f(-.0150, zf + .0010, .0044), f(.0150, zf + .0010, .0044)], .0038, 8 if lv == 0 else 5, lods)
            z = zf - .0530
            tube(kit, "staple", steel, s.curve([f(-.0070, z, -.0075), f(-.0070, z, .0080), f(-.0044, z, .0128), f(.0044, z, .0128), f(.0070, z, .0080), f(.0070, z, -.0075)], 3 if lv == 0 else 1), .0023, 7 if lv == 0 else 4, lods, TOUCHED)
        # Legs of angle iron, punched at their heads, a shoe on each.
        for sx in (-1., 1.):
            for sy in (-1., 1.):
                x, y = sx * (hw - .0060), sy * (hd - .0060)
                angle = [(.0360, 0.), (.0026, 0.), (.0008, .0008), (0., .0026), (0., .0360), (.0030, .0360), (.0030, .0042), (.0042, .0030), (.0360, .0030)] if lv == 0 else [(.0360, 0.), (0., 0.), (0., .0360), (.0030, .0360), (.0030, .0030), (.0360, .0030)]
                bar(kit, "leg", steel, [[(x - sx * u, y - sy * v, z) for u, v in angle] for z in (.0080, low + (.0003 if lv else .0002))], lods)
                if lv < 2: block(kit, "glide", black, s.top(0., x - sx * .0170, y - sy * .0170), (.0400, .0400, .0110), .0070, .0020, max(lv, 1), lods)
                if lv == 0:
                    for dz in (.0180, .0420):
                        head(kit, "leg bolt", steel, (s.front if sy < 0. else s.back)(y), ((x - sx * .0210) * (-sy), low - dz - .004), .0052, .0032, lods)
                    head(kit, "shelf bolt", steel, (s.front if sy < 0. else s.back)(y), ((x - sx * .0210) * (-sy), .1970), .0052, .0032, lods)
        # Gussets between leg and box.
        if lv == 0:
            for sx in (-1., 1.):
                for sy in (-1., 1.):
                    x, y = sx * (hw - .0092), sy * (hd - .0420)
                    bar(kit, "gusset", steel, [[(x + sx * w, y - sy * u, z) for u, z in ((0., low), (.0700, low), (0., low - .0700))] for w in (0., .0024)], lods, wear=False)
        # The lower shelf is a pan, its edges turned down, its front edge up; a bar on each side half way.
        d = hd - .0300
        pan = [(-d, .1900), (-d, .2380), (-d + .0006, .2396), (-d + .0024, .2400), (-d + .0024, .2386), (-d + .0014, .2376), (-d + .0014, .2120), (d, .2120), (d, .1900), (d - .0014, .1900), (d - .0014, .2104), (-d + .0014, .2104), (-d + .0014, .1900)] if lv == 0 else [(-d, .1900), (-d, .2400), (-d + .0024, .2400), (-d + .0024, .2120), (d, .2120), (d, .1900)]
        bar(kit, "lower shelf", steel, along(pan, -hw + .0092, hw - .0092), lods)
        if lv < 2:
            for sx in (-1., 1.): bar(kit, "stretcher", steel, [[(sx * (hw - .0092 - u), y, .5500 + v) for u, v in ((0., -.0120), (0., .0120), (.0020, .0120), (.0020, -.0100), (.0180, -.0100), (.0180, -.0120))] for y in (-hd + .0120, hd - .0120)], lods, wear=lv == 0)
    s.fits(kit, data, .0060)
    stuck = Stuck(kit, [("0", 0), ("1", 2)], "receiving desk")
    stuck.tape(s.front(-hd), -.230, .9300, -1.4)
    settle(kit)


# ---------------------------------------------------------------- woven wire
PAINT, WIRE, NET = "Painted_Metal", "Prop_WireMesh", "RunB_GalvSteel"      # the picture of the net, and bare wire of the same grey
WIDE, DEEP, THICK = .0318, .0127, .0027                 # the channel of the frames, as Unity has it
PITCH = .0381                                           # an inch and a half from wire to wire


def lattice(kit, lv, lods, x0, x1, z0, z1, name="woven wire"):
    """Wire of a tenth of an inch in diamonds. Near by every wire is there: those that rise to the right lie before those that fall, and each
    is bent a little where it meets the frame. Farther away it is Unity's picture of the same net."""
    if lv:
        import _struct_run as unity
        import _struct_common as S
        m = S.Mesh()
        unity._wire(m, -x1, -x0, z0, z1)
        net = m.part(kit, name, WIRE)
        for point in net.data.uv_layers[0].data: point.uv = (point.uv[0] * math.sqrt(.5), point.uv[1] * math.sqrt(.5))      # its diamonds are smaller by this
        return tell(net, lods, wear=False)
    body, r, step = Body(), .0024, PITCH * math.sqrt(2.)
    w, h = x1 - x0, z1 - z0
    for way in (1., -1.):
        y = -.0015 * way
        k = -int(h / step) - 1
        while k * step < w:
            # The wire starts on the left or below and ends on the right or above.
            a = (x0 + k * step, z0)
            t0, t1 = max(0., -k * step), min(h, w - k * step)
            k += 1
            if t1 - t0 < .010: continue
            p, q = (a[0] + t0, a[1] + t0), (a[0] + t1, a[1] + t1)
            if way < 0.: p, q = (x0 + x1 - p[0], p[1]), (x0 + x1 - q[0], q[1])
            dx, dz = (q[0] - p[0]), (q[1] - p[1])
            long = math.hypot(dx, dz)
            ux, uz = dx / long, dz / long
            ring = lambda c, out: [body.mesh.verts.new((c[0] - uz * r * math.cos(b), out + r * math.sin(b), c[1] + ux * r * math.cos(b))) for b in (math.radians(v) for v in (45., 135., 225., 315.))]
            rows = [ring(p, 0.), ring((p[0] + ux * .012, p[1] + uz * .012), y), ring((q[0] - ux * .012, q[1] - uz * .012), y), ring(q, 0.)] if long > .05 else [ring(p, 0.), ring(q, 0.)]
            for m, n in zip(rows, rows[1:]):
                for i in range(4): body.mesh.faces.new((m[i], m[(i + 1) % 4], n[(i + 1) % 4], n[i]))
    bmesh.ops.recalc_face_normals(body.mesh, faces=body.mesh.faces[:])
    return body.made(kit, name, NET, lods, wear=False)


def channel(kit, lv, lods, a, b, inward, name="frame", slot=PAINT):
    """A rolled channel from a to b (x, z), its web outside, its lips towards the net; the corners of a frame are welded."""
    n, h, t = Vector((inward[0], 0., inward[1])), DEEP / 2., THICK
    if lv == 0: section = [(.0009, -h + .0002), (.0002, -h + .0009), (0., -h + .0020), (0., h - .0020), (.0002, h - .0009), (.0009, h - .0002), (.0020, h), (WIDE - .0006, h), (WIDE, h - .0006), (WIDE, h - t), (t + .0010, h - t), (t, h - t - .0010), (t, -h + t + .0010), (t + .0010, -h + t), (WIDE, -h + t), (WIDE, -h + .0006), (WIDE - .0006, -h), (.0020, -h)]
    elif lv == 1: section = [(0., -h), (0., h), (WIDE, h), (WIDE, h - t), (t, h - t), (t, -h + t), (WIDE, -h + t), (WIDE, -h)]
    else: section = [(0., -h), (0., h), (WIDE, h), (WIDE, -h)]
    rings = [[Vector((p[0], 0., p[1])) + n * u + Vector((0., v, 0.)) for u, v in section] for p in (a, b)]
    return bar(kit, name, slot, rings, lods, wear=False)


def frame(kit, lv, lods, x0, x1, z0, z1, name="frame"):
    channel(kit, lv, lods, (x0, z0), (x0, z1), (1., 0.), name)
    channel(kit, lv, lods, (x1, z1), (x1, z0), (-1., 0.), name)
    channel(kit, lv, lods, (x1 - WIDE, z0), (x0 + WIDE, z0), (0., 1.), name)
    channel(kit, lv, lods, (x0 + WIDE, z1), (x1 - WIDE, z1), (0., -1.), name)
    if lv: return
    for x, sx in ((x0 + WIDE, 1.), (x1 - WIDE, -1.)):
        for z, sz in ((z0, 1.), (z1, -1.)):
            # The bead where a cross piece was welded between the uprights.
            for y in (-DEEP / 2., DEEP / 2.): tube(kit, "weld", PAINT, [Vector((x, y, z + sz * .0010)), Vector((x + sx * .0006, y, z + sz * WIDE * .5)), Vector((x, y, z + sz * (WIDE - .0010)))], lambda t: .0014 if .1 < t < .9 else .0009, 5, lods)


def stiffener(kit, lv, lods, x0, x1, z, y, name="stiffener"):
    """A flat bar across the net, and the clips that hold the wires to it."""
    lines = [(y - .0016, z - .0155), (y - .0016, z + .0155), (y - .0010, z + .0159), (y + .0016, z + .0159), (y + .0016, z - .0159), (y - .0010, z - .0159)] if lv == 0 else [(y - .0016, z - .0159), (y - .0016, z + .0159), (y + .0016, z + .0159), (y + .0016, z - .0159)]
    bar(kit, name, PAINT, along(lines, x0, x1), lods, wear=False)


def nut(kit, lods, plane, at, across, high, name, slot="Prop_SteelBlack"):
    """A nut on its washer, the end of the bolt standing out of it."""
    ring = lambda r, w, n=12: [plane(u, v, w) for u, v in s.circle(r, n, at)]
    Body().rings([ring(across * .78, .0012), ring(across * .82, .0006), ring(across * .82, 0.)]).fill(s.circle(across * .78, 12, at), [], plane, .0012).made(kit, name + " washer", slot, lods, wear=False)
    head(kit, name, slot, lambda u, v, w=0.: plane(u, v, w + .0012), at, across * .577, high, lods)
    Body().rings([ring(across * .24, high + .0042, 8), ring(across * .28, high + .0034, 8), ring(across * .28, high, 8)]).fill(s.circle(across * .24, 8, at), [], plane, high + .0042).made(kit, name + " end", slot, lods, wear=False)


def cage(kit, name):
    register()
    kitlib.register_slot(PAINT, (.45, .44, .40), .45)
    kitlib.register_slot(WIRE, (.40, .40, .38), .45)
    kitlib.register_slot(NET, (.32, .33, .31), .5)
    use(kit)
    return s.dress(kit, name)


def cage_panel(kit, name, width):
    """A panel between two posts: frame, net, a bar across its middle, the plates and bolts that hold it to the posts."""
    import _struct_run as unity
    data = cage(kit, name)
    z0, z1, hw = unity.PANEL_Y0, unity.PANEL_Y1, width / 2.
    mid = (z0 + z1) / 2.
    for lv in (0, 1, 2):
        lods = str(lv)
        frame(kit, lv, lods, -hw, hw, z0, z1)
        lattice(kit, lv, lods, -hw + THICK + .001, hw - THICK - .001, z0 + THICK + .001, z1 - THICK - .001) if lv == 0 else lattice(kit, lv, lods, -hw + WIDE - .004, hw - WIDE + .004, z0 + WIDE - .004, z1 - WIDE + .004)
        stiffener(kit, lv, lods, -hw + WIDE - .002, hw - WIDE + .002, mid, -(unity.WIRE_Z + .0040))
        if lv == 2: continue
        for sx in (-1., 1.):
            for z in (.32, mid, z1 - .30):
                if lv == 0: block(kit, "clamp plate", "Prop_SteelBlack", s.right(sx * hw) if sx > 0. else s.left(sx * hw), (.0280, .0460, .0058), .0030, .0006, 1, lods, (0., z))
                else: bar(kit, "clamp plate", "Prop_SteelBlack", [[(sx * (hw + w), u, z + v) for u, v in ((-.0140, -.0230), (.0140, -.0230), (.0140, .0230), (-.0140, .0230))] for w in (0., .0058)], lods, wear=False)
                if lv == 0:
                    for dz in (-.014, .014): nut(kit, lods, s.front(-DEEP / 2.), (sx * (hw - .0160), z + dz), .0111, .0050, "clamp nut")
    settle(kit)
    s.fits(kit, data, .0100)


def cage_post(kit):
    """A square tube on a plate that is bolted to the floor, a clip at its head."""
    import _struct_run as unity
    data = cage(kit, "Kit_WireCagePartition_Post")
    top = unity.CAGE_TOP
    for lv in (0, 1, 2):
        lods, n = str(lv), (3, 1, 1)[lv]
        bar(kit, "post", PAINT, [[(u, v, z) for u, v in rounded(.0508, .0508, .0045, n)] for z in (.0060, top - .0040)], lods, wear=False)
        block(kit, "floor shoe", PAINT, s.top(0.), (.0990, .0990, .0064), .0060, .0010, min(lv + 1, 2), lods)
        block(kit, "deck clip", PAINT, s.top(top - .0040), (.0560, .0560, .0038), .0030, .0006, min(lv + 1, 2), lods)
        if lv == 2: continue
        bar(kit, "clip leg", PAINT, [[(.0254 + u, v, z) for u, v in ((0., -.0240), (.0038, -.0240), (.0038, .0240), (0., .0240))] for z in (top - .0520, top - .0030)], lods, wear=False)
        if lv == 0:
            # Welded all round.
            tube(kit, "weld", PAINT, [Vector((u, v, .0068)) for u, v in rounded(.0530, .0530, .0060, 2)] + [Vector((.0205, -.0265, .0068))], .0024, 5, lods)
            for x, y in ((-.0370, .0370), (.0370, -.0370)): nut(kit, lods, s.top(.0064), (x, y), .0143, .0070, "anchor nut")
            for x, y in ((-.0370, -.0370), (.0370, .0370)): Body().fill(s.circle(.0062, 12, (x, y)), [], s.top(.0066), 0.).made(kit, "spare hole", "Prop_SteelBlack", lods, wear=False)
            nut(kit, lods, s.right(.0292, 0., top - .0270), (0., 0.), .0111, .0050, "clip bolt")
    settle(kit)
    s.fits(kit, data, .0080)


def cage_door(kit):
    """The door of the cage. Its hinges, its bolt, its hasp and the lock are Unity's, which were drawn from the real ones; the frames, the net
    and the brace are like those of the panels beside it."""
    import _struct_run as unity
    data = cage(kit, "Kit_WireCagePartition_Door")
    mine = ("leaf frame", "leaf wire", "leaf stiffener", "leaf brace", "head", "transom frame", "transom wire")
    hw, open_, z0, zd, z1 = unity.DOOR_W / 2., unity.OPEN_HW, unity.PANEL_Y0, unity.DOOR_Y1, unity.PANEL_Y1
    for lv in (0, 1, 2):
        lods, before, meta = str(lv), list(kit.parts), copy.deepcopy(kit.meta)
        unity.cage_door(kit, lv)
        kit.meta = meta
        for part in [p for p in kit.parts if p not in before]:
            if part.name.split(".")[0] in mine:
                kit.parts.remove(part)
                bpy.data.objects.remove(part)
            else: tell(part, lods, wear=False)
        frame(kit, lv, lods, -hw, hw, z0, zd, "leaf frame")
        frame(kit, lv, lods, -open_, open_, zd + .038, z1, "transom frame")
        bar(kit, "head", PAINT, along([(-.0064, zd + .0070), (-.0064, zd + .0370), (.0064, zd + .0370), (.0064, zd + .0070)], -open_, open_), lods, wear=False)
        inset = THICK + .001 if lv == 0 else WIDE - .004
        lattice(kit, lv, lods, -hw + inset, hw - inset, z0 + inset, zd - inset, "leaf wire")
        lattice(kit, lv, lods, -open_ + inset, open_ - inset, zd + .038 + inset, z1 - inset, "transom wire")
        stiffener(kit, lv, lods, -hw + WIDE - .002, hw - WIDE + .002, 1.060, -(unity.WIRE_Z + .0040), "leaf stiffener")
        if lv == 2: continue
        # The brace runs from the lower hinge up to the bar on the side of the lock, and keeps the leaf from sagging.
        a, b = Vector((hw - WIDE, unity.WIRE_Z + .0042, z0 + WIDE)), Vector((-hw + WIDE, unity.WIRE_Z + .0042, 1.060 - .016))
        way = (b - a).normalized()
        side = Vector((-way.z, 0., way.x)) * .0125
        bar(kit, "leaf brace", PAINT, [[p - side + Vector((0., -.0016, 0.)), p + side + Vector((0., -.0016, 0.)), p + side + Vector((0., .0016, 0.)), p - side + Vector((0., .0016, 0.))] for p in (a, b)], lods, wear=False)
    settle(kit)
    s.fits(kit, data, .0060)


def build_WireCagePartition_Panel1520(kit):
    cage_panel(kit, "Kit_WireCagePartition_Panel1520", panel_width("Kit_WireCagePartition_Panel1520"))


def build_WireCagePartition_Panel760(kit): cage_panel(kit, "Kit_WireCagePartition_Panel760", panel_width("Kit_WireCagePartition_Panel760"))
def build_WireCagePartition_Post(kit): cage_post(kit)
def build_WireCagePartition_Door(kit): cage_door(kit)


def panel_width(name):
    """How wide Unity made it: between the faces of two posts."""
    return json.loads((s.library() / "Assets/Resources/Props/Models" / (name + ".json")).read_text(encoding="utf-8"))["panelWidth"]
