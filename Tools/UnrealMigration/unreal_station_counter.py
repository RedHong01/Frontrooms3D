"""The security counter for the Unreal build only. Unity's section, sizes, stands and collision, with its front built the way a
joiner builds one: laminate boards that stand 4 mm apart before a dark carcass, their dark core showing where the edge was filed, a
stainless plate held by screws, a vinyl toe with a cove, and a shadow line under the oak. The word SECURITY hangs in the middle of the
two lengths that always stand together, so the boards are shared out round it: 45 cm, 105 cm, 45 cm. gen_unreal_props.py takes the
parts made here instead of the ones named in PLAIN.
"""
import math

from mathutils import Vector

import _station_common as sc
import _station_desk_common as dc
import kitlib
import station_counter as unity

NAME = unity.NAME
LODS, SMOOTH_ANGLE = unity.LODS, unity.SMOOTH_ANGLE
PLAIN = {"toe base", "fascia", "fascia kick rail", "fascia reveal"}
GAP, SHADOW = .004, .003                      # between two boards, under the oak
THICK, PLATE_T, PLATE_H = .019, .0012, .130
PLATE, GUARD = "Station_StainlessGuard_Kick", "Station_StainlessGuard"      # polished by thirty years of shoes; as on the station's corners
# An end panel lies within the last 25 mm of a length, so its face and the ends of the tops shared one plane and fought over it. It covers
# them by this much on either side, and the outer boards stop before it.
COVER = .0015
END = .025 + COVER
# Where the boards of a length begin and end, from the visitor's left. The middle one belongs to the long piece and reaches over the short.
BOARDS = {1.20: ((.60 - END, .15), (.15, -.90)), .75: ((.075, -.375 + END),)}
_LONG = ("Prop_Vinyl", "Prop_LaminateGrey", "Prop_PVCEdge", "Prop_WoodOak", "Prop_SteelBlack", "Prop_LaminateBeige")
_SHORT = ("Prop_Vinyl", "Prop_LaminateGrey", "Prop_WoodOak", "Prop_PVCEdge", "Prop_SteelBlack", "Prop_LaminateBeige")
# The title's scenes give each level of a model its finishes by number. New ones follow these.
SLOTS = {"Kit_StationCounter_Run120": (_LONG + ("Prop_PlasticBlack", "Prop_PlasticBeige"), _LONG + ("Prop_PlasticBeige", "Prop_PlasticBlack"),
                                       _LONG + ("Prop_PlasticBeige",)),
         "Kit_StationCounter_Run075": (_SHORT,) * 3,
         "Kit_StationCounter_End": (("Prop_LaminateGrey", "Prop_PVCEdge", "Prop_WoodOak", "Prop_Vinyl"),) * 2 + (("Prop_LaminateGrey", "Prop_PVCEdge", "Prop_WoodOak"),)}


def toe(kit, width):
    """Vinyl on a kick board: its foot rolls out onto the floor and its lip is thin."""
    face = unity.FASCIA_Z1 - unity.TOE_SET
    line = [(face - .012, 0.), (face + .009, 0.), (face + .009, .0014)]
    for k in range(1, 7):
        a = math.radians(90. * k / 6)
        line.append((face + .009 - .009 * math.sin(a), .0014 + .0090 * (1. - math.cos(a))))
    line += [(face, unity.TOE_H - .004), (face - .0015, unity.TOE_H), (face - .012, unity.TOE_H)]
    sc.extrude_zy(kit, line, width, 0., unity.TOE, bevel=0., name="cove toe")


def screw(kit, x, y, z, turn):
    head = sc.cyl(kit, .0040, .0011, (x, y, z + .00055), "z", GUARD, verts=20, bevel=.0005, segments=3, name="screw head")
    for angle in (turn, turn + 90.):
        slot = sc.box(kit, (.0042, .0009, .0003), (x, y, z + .00112), unity.STEEL, bevel=0., name="screw cross")
        slot.rotation_mode = "XYZ"
        slot.rotation_euler = (0., math.radians(angle), 0.)
    return head


def sheet(kit, x0, x1, y0, y1, z, number):
    """A thin plate is never quite flat: it hollows between its screws by half a millimetre, and lies tight at its edge."""
    import bmesh
    across, up = max(8, round((x1 - x0) / .02)), 8
    mesh = bmesh.new()

    def lift(u, v):
        rim = min(u, 1. - u) * 9., min(v, 1. - v) * 4.
        rim = min(1., rim[0]) * min(1., rim[1])
        return .00055 * rim * (.55 + .45 * math.sin(6.3 * u * (1.7 + .4 * number) + 1.9 * number) * math.cos(3.1 * v + number))

    rows = [[mesh.verts.new(sc.B(x0 + (x1 - x0) * i / across, y0 + (y1 - y0) * j / up, z + PLATE_T + lift(i / across, j / up)))
             for i in range(across + 1)] for j in range(up + 1)]
    for j in range(up):
        for i in range(across):
            mesh.faces.new((rows[j][i], rows[j + 1][i], rows[j + 1][i + 1], rows[j][i + 1]))
    # The edge: a hair of a round and the way back to the laminate.
    loop = [rows[0][i] for i in range(across + 1)] + [rows[j][across] for j in range(1, up + 1)] + \
           [rows[up][i] for i in range(across - 1, -1, -1)] + [rows[j][0] for j in range(up - 1, 0, -1)]
    middle = sc.B((x0 + x1) / 2, (y0 + y1) / 2, z)
    for out, back in ((.0004, .0004), (.0004, PLATE_T)):
        ring = []
        for vert in loop:
            at = vert.co.copy()
            for axis, half in ((0, (x1 - x0) / 2), (2, (y1 - y0) / 2)):
                off = at[axis] - middle[axis]
                if abs(abs(off) - half) < .0006: at[axis] += math.copysign(out if back == .0004 else 0., off)
            at[1] = -(z + PLATE_T - back) if back < PLATE_T else -z
            ring.append(mesh.verts.new(at))
        for a in range(len(loop)):
            b = (a + 1) % len(loop)
            mesh.faces.new((loop[a], loop[b], ring[b], ring[a]))
        loop = ring
    bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces)
    return kit._new_object("kick plate", mesh, PLATE, "metres", "xz")


ARRIS = .0011         # what the file takes off the edge of a laminated board: there its dark core shows


def board(kit, x0, x1, y0, y1, face, back, name):
    """A laminated board seen from the front (+z): grey sheet, dark filed arris all round, grey banded edges."""
    import bmesh
    corners = ((x0, y0), (x1, y0), (x1, y1), (x0, y1))
    inner = [(x + (ARRIS if x == x0 else -ARRIS), y + (ARRIS if y == y0 else -ARRIS)) for x, y in corners]
    sheet_, line = bmesh.new(), bmesh.new()
    at = lambda mesh, x, y, z: mesh.verts.new(sc.B(x, y, z))
    sheet_.faces.new([at(sheet_, x, y, face) for x, y in inner])
    for k in range(4):
        n = (k + 1) % 4
        line.faces.new([at(line, *inner[k], face), at(line, *inner[n], face), at(line, *corners[n], face - ARRIS), at(line, *corners[k], face - ARRIS)])
        sheet_.faces.new([at(sheet_, *corners[k], face - ARRIS), at(sheet_, *corners[n], face - ARRIS), at(sheet_, *corners[n], back), at(sheet_, *corners[k], back)])
    for mesh, slot, what in ((sheet_, unity.GREY, name), (line, unity.EDGE, name + " core")):
        middle = Vector(sc.B((x0 + x1) / 2, (y0 + y1) / 2, back))
        for polygon in mesh.faces:
            polygon.normal_update()
            if polygon.normal.dot(polygon.calc_center_median() - middle) < 0.: polygon.normal_flip()
        kit._new_object(what, mesh, slot, "metres", "xz")


def plain_box(kit, corners, slot, name, levels):
    """The box round some points, with no round on it, for the levels that are seen from afar."""
    import bmesh
    low, high = (Vector([pick(corner[axis] for corner in corners) for axis in range(3)]) for pick in (min, max))
    cube = bmesh.new()
    bmesh.ops.create_cube(cube, size=1.)
    for vert in cube.verts:
        vert.co = Vector([low[axis] if vert.co[axis] < 0. else high[axis] for axis in range(3)])
    kit._new_object(name, cube, slot, "metres", "xz")["fr_lods"] = levels


def levels(kit):
    """Three levels built by hand, because a collapse folds boxes like these into triangles: all of it, all but the small things and
    the hollows of the plates, and plain boxes."""
    import bpy
    bpy.context.view_layer.update()
    for part in list(kit.parts):
        if "fr_lods" in part: continue
        fine, core = part.name.startswith(("kick plate", "cove toe")), part.name.startswith(("front panel core", "end panel"))
        near, far = not part.get("fr_lod1_drop"), not part.get("fr_lod2_drop") and not core
        for key in ("fr_lod1_drop", "fr_lod2_drop"):
            if key in part: del part[key]
        part["fr_lods"] = "01" if near and not fine else "0"
        plain = ("1" if fine else "") + ("2" if far or fine else "")
        if not plain: continue
        plain_box(kit, [part.matrix_world @ Vector(corner) for corner in part.bound_box], part.data.materials[0].name, part.name + " plain", plain)


def front(kit, width):
    top = unity.LEDGE_TOP - unity.LEDGE_T
    face, half = unity.FASCIA_Z1, width / 2
    toe(kit, width)
    # What shows in the gaps.
    sc.box(kit, (width, top - unity.TOE_H, face - THICK - unity.FASCIA_Z0), (0., (top + unity.TOE_H) / 2, (unity.FASCIA_Z0 + face - THICK) / 2),
           unity.TOE, bevel=0., name="carcass")
    for k, (left, right) in enumerate(BOARDS[width]):
        # Against an end panel a board stops short by half a gap, like against its neighbour.
        x0, x1 = right + GAP / 2, left - GAP / 2
        low, high = unity.TOE_H, top - SHADOW
        board(kit, x0, x1, low, high, face, face - THICK, "front panel")
        edge, y0 = .006, unity.TOE_H + .006
        sheet(kit, x0 + edge, x1 - edge, y0, y0 + PLATE_H, face, k + round(width * 10))
        across = 5 if x1 - x0 > .6 else 3
        for n, x in enumerate(x0 + .022 + (x1 - x0 - .044) * i / (across - 1) for i in range(across)):
            for m, y in enumerate((y0 + .013, y0 + PLATE_H - .013)):
                screw(kit, x, y, face + PLATE_T, 17. + 41. * n + 67. * m + 23. * k)


def slots():
    for slot in (PLATE, GUARD):
        kitlib.register_slot(slot, (.66, .66, .64), .30, 1.)


PROUD = .004          # an end panel stands a little before the front, so that panels and plates stop against it


def guard(kit, half, y0, y1, front):
    """Bent sheet round the edge of an end panel that every trolley meets, like the guards on the station's corners."""
    outer, face, back, bend = half + PLATE_T, front + PLATE_T, front - .025, .0018
    line = [(-outer, back)]
    for side in (-1, 1):
        for k in range(5):
            a = math.radians(90. * k / 4)
            a = (math.sin(a), math.cos(a)) if side > 0 else (math.cos(a), math.sin(a))
            line.append((side * (outer - bend + bend * a[0]), face - bend + bend * a[1]))
    line += [(outer, back), (half, back), (half, front), (-half, front), (-half, back)]
    dc.tri(kit.extrude([(-x, -z) for x, z in line], y1 - y0, (0., 0., (y0 + y1) / 2), GUARD, plane="xy", bevel=.0003, segments=1, name="edge guard"))
    for side in (-1, 1):
        for y in (y0 + .05, (y0 + y1) / 2, y1 - .05):
            sc.cyl(kit, .0034, .0010, (side * (outer + .0005), y, front - .013), "x", GUARD, verts=18, bevel=.0004, segments=2, name="screw head")


def build_end(kit):
    """The panel that closes the counter: laminate on both faces, banded edges, down to the floor, with its own narrow plate."""
    slots()
    thick, top, back = .025 + 2 * COVER, unity.LEDGE_TOP - unity.LEDGE_T - SHADOW, unity.WORK_TOP
    front = unity.FASCIA_Z1 + PROUD
    # One board, cut to the counter's section: up to the oak on the visitor's side, to the work surface on the staff's.
    outline = [(-.30, 0.), (front, 0.), (front, top), (0., top), (0., back), (-.30, back)]
    dc.tri(sc.extrude_zy(kit, outline, thick, 0., unity.GREY, bevel=.0012, segments=3, name="end panel"))
    for (z0, z1), high in (((0., front), top), ((-.30, 0.), back)):
        plain_box(kit, [sc.B(-thick / 2, 0., z0), sc.B(thick / 2, high, z1)], unity.GREY, "end panel plain", "2")
    sc.box(kit, (thick + .0008, .002, .2992), (0., back + .0008, -.1496), unity.EDGE, bevel=.0008, segments=2, name="work band")
    sc.box(kit, (thick + .0008, top - back - .002, .002), (0., (top + back) / 2, -.0008), unity.EDGE, bevel=.0008, segments=2, name="riser band")
    sc.box(kit, (thick + .0008, back - .002, .002), (0., back / 2, -.3008), unity.EDGE, bevel=.0008, segments=2, name="back band")
    # The run of the oak ends within this cap, so the cap lies a hair lower.
    crown = unity.LEDGE_TOP - .0005
    line = [(0., unity.LEDGE_TOP - unity.LEDGE_T - .0005), (.3205, unity.LEDGE_TOP - unity.LEDGE_T - .0005), (.3205, crown), (0., crown)]
    sc.extrude_zy(kit, line, thick + .001, 0., unity.OAK, bevel=.0015, segments=3, name="ledge end cap")
    sc.box(kit, (thick + .002, unity.TOE_H, .596), (0., unity.TOE_H / 2, 0.), unity.TOE, bevel=.0008, segments=2, name="base")
    guard(kit, thick / 2, unity.TOE_H + .002, top - .002, front)
    kit.collider(sc.B(0, unity.LEDGE_TOP / 2, 0.0), sc.BS(.025, unity.LEDGE_TOP, 0.60))
    kit.tag("station", "counter")
    sc.auto_lod_drops(kit)
    levels(kit)
    sc.lods(kit, 4.0, 10.0, 60.0, (1200, 400, 60))
    sc.station_meta(kit, "floor, centred on the 25 mm panel", "")


def build(kit, width=1.20, extras=True):
    slots()
    box, extrude = sc.box, sc.extrude_zy
    sc.box = lambda *a, name="box", **b: None if name in PLAIN else box(*a, name=name, **b)
    try:
        drops = sc.auto_lod_drops
        # Unity's build ends with its own bookkeeping; the new front has to be there before that.
        sc.auto_lod_drops = lambda k, *a, **b: (setattr(sc, "box", box), front(k, width), drops(k, *a, **b), levels(k))
        unity.build_run(kit, width, extras)
    finally:
        sc.box, sc.extrude_zy, sc.auto_lod_drops = box, extrude, drops


def build_short(kit):
    build(kit, .75, False)
    kit.meta["budget"] = [2500, 850, 110]
