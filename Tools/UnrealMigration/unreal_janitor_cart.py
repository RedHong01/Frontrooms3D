"""The janitor's cart for the Unreal build only. In Unity's budget its bucket, wringer and mop are plain boxes. Here they are what they
stand for: a moulded tub with a lip, a spout and a bail, a side press with slots and a lever, a string mop that hangs over it, a bag that
sags from its hoop, tyres on hubs, and a folded floor sign on the push handle.

Size, origin, collision and the finishes the title counts by number stay Unity's (Tools/Blender/frontrooms_kit/assets/run_janitor_cart.py).
Everything is placed by formula, so every export is the same. Blender axes: x along the cart, the bucket at -x, z up.
"""
import math
import random

import bmesh
import bpy
from mathutils import Matrix, Vector, noise

import _run_b_common as B
import kitlib
import run_janitor_cart as unity

NAME, SMOOTH_ANGLE, REFINE = unity.NAME, 38.0, False
CART, BAG, YELLOW, BLACK = unity.CART, unity.BAG, unity.YELLOW, unity.BLACK
PAPER, WOOD, STEEL, COTTON, CLEAR = "Prop_Paper", "Prop_WoodOak", "RunB_GalvSteel", "Prop_Canvas", "RunB_CabinetWhite"
SLOTS = {NAME: ((CART, BAG, BLACK, YELLOW),) * 3}
DECK = unity.DECK_Z                       # the top of the platform
X0, X1 = unity.SHELF_X0, unity.SHELF_X1   # the shelf body
BUCKET, FLOOR = -.30, DECK + .02          # the middle of the bucket and what it stands on
HALF = .276                               # the outside of the side panels


def fine(lv, *counts):
    return counts[lv]


# ---------------------------------------------------------------- shapes
def ring(width, depth, radius, z, lv, centre=(0., 0.), corner=(7, 3, 1), side=(6, 2, 1)):
    """A rounded rectangle at height z, counter-clockwise, with points along its straight sides that something can push at."""
    corner, side = fine(lv, *corner), fine(lv, *side)
    hw, hd = width / 2., depth / 2.
    radius = min(radius, hw - 1e-4, hd - 1e-4)
    points = []
    for quarter, (sx, sy) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
        mx, my = sx * (hw - radius), sy * (hd - radius)
        for k in range(corner + 1):
            a = math.radians(90. * quarter + 90. * k / corner)
            points.append(Vector((mx + radius * math.cos(a), my + radius * math.sin(a), 0.)))
        # On to the next corner.
        sx, sy = ((-1, 1), (-1, -1), (1, -1), (1, 1))[quarter]
        a = math.radians(90. * (quarter + 1))
        there = Vector((sx * (hw - radius) + radius * math.cos(a), sy * (hd - radius) + radius * math.sin(a), 0.))
        here = points[-1].copy()
        points += [here.lerp(there, k / side) for k in range(1, side)]
    return [Vector((p.x + centre[0], p.y + centre[1], z)) for p in points]


def loft(kit, name, rings, slot, start=True, end=True, turn=None, round_=False):
    """A skin over rings of equal count. round_: the last ring meets the first, like a tyre."""
    mesh = bmesh.new()
    rows = [[mesh.verts.new(turn @ p if turn else p) for p in points] for points in rings]
    if round_: rows, start, end = rows + [rows[0]], False, False
    count = len(rows[0])
    for a, b in zip(rows, rows[1:]):
        for i in range(count):
            j = (i + 1) % count
            mesh.faces.new((a[i], a[j], b[j], b[i]))
    if start: mesh.faces.new(rows[0][::-1])
    if end: mesh.faces.new(rows[-1])
    bmesh.ops.triangulate(mesh, faces=[f for f in mesh.faces if len(f.verts) > 4], quad_method="BEAUTY", ngon_method="BEAUTY")
    if start or end or round_:
        bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces)
    return kit._new_object(name, mesh, slot, "metres", "xz")


def pipe(kit, name, points, radius, slot, sides, caps=True):
    """A round rod along points, thicker or thinner where radius is a function of 0 to 1. A finish runs along it, like the grain of a stick."""
    points = [Vector(p) for p in points]
    mesh, rows = bmesh.new(), []
    side = None
    for i, p in enumerate(points):
        ahead = (points[min(i + 1, len(points) - 1)] - points[max(i - 1, 0)]).normalized()
        if side is None: side = ahead.orthogonal().normalized()
        side = (side - ahead * side.dot(ahead)).normalized()
        up = ahead.cross(side)
        r = radius(i / (len(points) - 1)) if callable(radius) else radius
        rows.append([mesh.verts.new(p + r * (math.cos(a) * side + math.sin(a) * up)) for a in (2. * math.pi * k / sides for k in range(sides))])
    layer, far = mesh.loops.layers.uv.verify(), [0.]
    for a, b in zip(points, points[1:]): far.append(far[-1] + (b - a).length)
    wide = (radius(.5) if callable(radius) else radius) * 2. * math.pi / sides
    for row, (a, b) in enumerate(zip(rows, rows[1:])):
        for i in range(sides):
            j = (i + 1) % sides
            face = mesh.faces.new((a[i], a[j], b[j], b[i]))
            for loop, (along, around) in zip(face.loops, ((row, i), (row, i + 1), (row + 1, i + 1), (row + 1, i))): loop[layer].uv = (far[along], around * wide)
    for row in (rows[0][::-1], rows[-1]) if caps else ():
        face = mesh.faces.new(row)
        for loop in face.loops: loop[layer].uv = (loop.vert.co.x, loop.vert.co.y)
    return kit._new_object(name, mesh, slot, "keep", "xz")


def curve(points, steps):
    """A smooth line through points (Catmull-Rom)."""
    p = [Vector(q) for q in points]
    p = [2. * p[0] - p[1]] + p + [2. * p[-1] - p[-2]]
    out = []
    for a, b, c, d in zip(p, p[1:], p[2:], p[3:]):
        for k in range(steps):
            t = k / steps
            out.append(.5 * (2. * b + (c - a) * t + (2. * a - 5. * b + 4. * c - d) * t * t + (3. * b - a - 3. * c + d) * t ** 3))
    return out + [p[-2]]


def words(kit, name, text, size, place, slot, lv, spacing=1.):
    """Printed letters: a thin skin that lies on place's own plane (x to the right, y up, z out)."""
    line = bpy.data.curves.new(name, "FONT")
    line.body, line.size, line.align_x, line.align_y = text, size, "CENTER", "CENTER"
    line.space_character, line.space_line = spacing, .82
    line.resolution_u = fine(lv, 3, 1, 1)
    line.font = bpy.data.fonts.load(str(kitlib_root() / "Assets/Fonts/Period1990/Archivo/Archivo-Black.ttf"), check_existing=True)
    holder = bpy.data.objects.new(name, line)
    bpy.context.scene.collection.objects.link(holder)
    bpy.context.view_layer.update()
    flat = bpy.data.meshes.new_from_object(holder.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bpy.data.objects.remove(holder)
    mesh = bmesh.new()
    mesh.from_mesh(flat)
    bmesh.ops.triangulate(mesh, faces=mesh.faces)
    mesh.transform(place)
    bpy.data.meshes.remove(flat)
    kit._new_object(name, mesh, slot, "metres", "xz")


def kitlib_root():
    from pathlib import Path
    return Path(kitlib.__file__).resolve().parents[3]


# ---------------------------------------------------------------- the cart
def platform(kit, lv):
    """The moulded deck: narrower than the body, so that the big wheels stand beside it, with a tray for the bucket."""
    middle, length, width = -.0325, 1.055, .462
    rings = [ring(length - .02, width - .02, .045, .130, lv, (middle, 0.)), ring(length, width, .055, .137, lv, (middle, 0.)),
             ring(length, width, .055, .160, lv, (middle, 0.)), ring(length - .008, width - .008, .051, .1615, lv, (middle, 0.)),
             ring(length - .008, width - .008, .051, .1655, lv, (middle, 0.)), ring(length, width, .055, .167, lv, (middle, 0.)),
             ring(length, width, .055, .191, lv, (middle, 0.)), ring(length - .006, width - .006, .052, .1975, lv, (middle, 0.)),
             ring(length - .020, width - .020, .045, DECK, lv, (middle, 0.))]
    loft(kit, "deck", rings if lv < 2 else [rings[0], rings[2], rings[6], rings[8]], CART)
    if lv == 2: return
    at = (BUCKET, 0.)
    loft(kit, "bucket tray", [ring(.505, .438, .050, DECK - .001, lv, at), ring(.500, .433, .048, DECK + .018, lv, at), ring(.492, .425, .045, DECK + .022, lv, at),
                              ring(.482, .415, .040, DECK + .022, lv, at), ring(.474, .407, .037, DECK + .018, lv, at), ring(.470, .403, .035, FLOOR - .014, lv, at)],
         CART, start=False)


def body(kit, lv):
    """Two moulded side panels with a sunk field, shelves with a lip, and a tray on top."""
    middle, length, low, high = (X0 + X1) / 2, X1 - X0, DECK - .004, DECK + .752
    def side_ring(inset, y):
        # In the plane of the panel: ring() lies flat, so its y becomes the height.
        return [Vector((p.x + middle, y, p.y + (low + high) / 2)) for p in ring(length - 2 * inset, high - low - 2 * inset, max(.050 - inset, .012), 0., lv)]
    for side in (-1, 1):
        steps = [(.006, HALF - .026), (0., HALF - .022), (0., HALF - .006), (.004, HALF - .001), (.008, HALF), (.032, HALF), (.036, HALF - .0015), (.038, HALF - .005)]
        loft(kit, "side panel", [side_ring(i, side * y) for i, y in (steps if lv < 2 else (steps[0], steps[3]))], CART)
    for z in (DECK + .020, DECK + .360):
        B.box(kit, (length - .012, 2 * HALF - .050, .022), (middle, 0., z), CART, w=.004, lv=lv, name="shelf")
        if lv < 2:
            B.box(kit, (.012, 2 * HALF - .050, .034), (X0 + .012, 0., z + .010), CART, w=.004, lv=lv, name="shelf lip")
    at = (middle, 0.)
    top = DECK + .752
    rings = [ring(length + .030, 2 * HALF - .008, .040, top - .004, lv, at), ring(length + .044, 2 * HALF + .006, .046, top + .006, lv, at),
             ring(length + .044, 2 * HALF + .006, .046, top + .036, lv, at), ring(length + .036, 2 * HALF - .002, .042, top + .0415, lv, at),
             ring(length + .022, 2 * HALF - .016, .036, top + .0415, lv, at), ring(length + .014, 2 * HALF - .024, .032, top + .036, lv, at),
             ring(length + .008, 2 * HALF - .030, .029, top + .012, lv, at)]
    loft(kit, "top tray", rings if lv < 2 else [rings[0], rings[1], rings[3], rings[4], rings[6]], CART)
    # The push handle: a bar between two moulded arms.
    y, z, x = HALF - .040, DECK + .725, X0 - .062
    pipe(kit, "push handle", curve([(X0 + .010, -y, z - .030), (x + .012, -y + .004, z - .006), (x, -y + .034, z), (x, 0., z), (x, y - .034, z), (x + .012, y - .004, z - .006),
                                    (X0 + .010, y, z - .030)], fine(lv, 7, 3, 1)), .0135, CART, fine(lv, 18, 8, 5))


def wheels(kit, lv):
    count = fine(lv, 44, 20, 10)
    def lathe(name, profile, centre, slot, across, round_=False):
        """Turned round the axle: profile is (radius, distance out along the axle)."""
        rows = [[Vector((centre[0] + r * math.cos(a), centre[1] + across * out, centre[2] + r * math.sin(a))) for a in (2. * math.pi * k / count for k in range(count))]
                for r, out in profile]
        loft(kit, name, rows, slot, round_=round_)
    for side in (-1, 1):
        at = (X1 - .080, side * .259, .100)
        lathe("tyre", [(.070, -.018), (.090, -.0195), (.0972, -.0165), (.0998, -.009), (.100, 0.), (.0998, .009), (.0972, .0165), (.090, .0195), (.070, .018)] if lv < 2
              else [(.070, -.018), (.100, -.012), (.100, .012), (.070, .018)], at, BLACK, side, True)
        hub = [(.0705, -.012), (.0715, .0155), (.066, .017), (.0625, .012), (.030, .0105), (.026, .018), (.016, .0195), (.012, .0205)]
        lathe("hub", hub if lv < 2 else [hub[0], hub[2], hub[6]], at, CART, side)
        if lv == 0:
            for k in range(5):
                # The holes between the spokes.
                a = 2. * math.pi * (k + .25) / 5
                kit.cylinder(.0125, .0008, (at[0] + .046 * math.cos(a), at[1] + side * .0116, at[2] + .046 * math.sin(a)), BLACK, verts=16, rot=(90, 0, 0), bevel=1e-5, segments=1,
                             name="hub hole")
            lathe("axle cap", [(.0095, .015), (.0095, .0225), (.007, .0238)], at, STEEL, side)
        # A caster: wheel, fork and the plate it swivels on. They never stand straight.
        x, y, r = -.462, side * .178, .0375
        turn = Matrix.Translation((x, y, 0.)) @ Matrix.Rotation(math.radians(24. if side > 0 else -37.), 4, "Z")
        rows = [[turn @ Vector((-.020 + a * math.cos(t), out, r + a * math.sin(t))) for t in (2. * math.pi * k / fine(lv, 28, 14, 8) for k in range(fine(lv, 28, 14, 8)))]
                for a, out in ((.012, -.0125), (.033, -.0125), (r - .0008, -.009), (r, 0.), (r - .0008, .009), (.033, .0125), (.012, .0125))]
        loft(kit, "caster", rows, BLACK)
        if lv < 2:
            for out in (-.0165, .0165):
                part = B.box(kit, (.030, .0022, .062), (0., 0., 0.), STEEL, w=.0008, lv=lv, name="caster fork")
                part.matrix_world = turn @ Matrix.Translation((-.012, out, .064)) @ Matrix.Rotation(math.radians(-14.), 4, "Y")
            part = B.box(kit, (.044, .040, .003), (0., 0., 0.), STEEL, w=.0008, lv=lv, name="caster crown")
            part.matrix_world = turn @ Matrix.Translation((-.002, 0., .0955))
            B.cyl(kit, .016, .036, (x, y, .114), STEEL, lv=lv, w=.001, name="caster stem", lo=12)


# ---------------------------------------------------------------- the bucket
def bucket(kit, lv):
    at = (BUCKET, 0.)
    def pushed(points, spout):
        """A spout in the end that faces away from the body, and two shallow ribs in each long side."""
        out = []
        for p in points:
            p = p.copy()
            x, y = p.x - BUCKET, p.y
            if x < 0. and spout > 0.:
                p.x -= .030 * spout * math.exp(-(y / .036) ** 2)
            out.append(p)
        return out
    side = (10, 5, 2)
    # width, depth, radius, height, spout
    outer = [(.306, .226, .040, .000, 0.), (.322, .242, .046, .004, 0.), (.330, .250, .050, .014, 0.), (.333, .253, .050, .040, 0.), (.341, .261, .052, .046, 0.),
             (.366, .286, .057, .160, 0.), (.386, .306, .062, .262, .25), (.391, .311, .063, .285, .85), (.3935, .3135, .064, .292, 1.), (.411, .331, .070, .2935, 1.),
             (.4145, .3345, .072, .2965, 1.), (.4145, .3345, .072, .3095, 1.), (.411, .331, .070, .3130, 1.), (.392, .312, .063, .3130, 1.), (.3865, .3065, .061, .3095, 1.),
             (.383, .303, .060, .285, .85), (.376, .296, .058, .246, .15)]
    if lv == 2: outer = [outer[k] for k in (1, 4, 8, 10, 12, 14, 16)]
    rings = [pushed(ring(w, d, r, FLOOR + z, lv, at, side=side), s) for w, d, r, z, s in outer]
    loft(kit, "bucket", rings, YELLOW, end=False)
    # Grey water, a hand below the lip.
    level = [Vector((p.x, p.y, FLOOR + .246)) for p in rings[-1]]
    mesh = bmesh.new()
    mesh.faces.new([mesh.verts.new(p) for p in level])
    bmesh.ops.triangulate(mesh, faces=mesh.faces)
    kit._new_object("dirty water", mesh, BLACK, "metres", "xz")
    if lv < 2:
        # The wire bail, laid down over the spout's end, with its grip.
        r = .0035
        bail = curve([(BUCKET + .012, -.1690, FLOOR + .300), (BUCKET - .080, -.1745, FLOOR + .3055), (BUCKET - .180, -.160, FLOOR + .3195), (BUCKET - .2255, -.090, FLOOR + .3215),
                      (BUCKET - .2325, 0., FLOOR + .3225), (BUCKET - .2255, .090, FLOOR + .3215), (BUCKET - .180, .160, FLOOR + .3195), (BUCKET - .080, .1745, FLOOR + .3055),
                      (BUCKET + .012, .1690, FLOOR + .300)], fine(lv, 7, 3, 1))
        pipe(kit, "bail", bail, r, STEEL, fine(lv, 10, 6, 4))
        pipe(kit, "bail grip", [(BUCKET - .2320, -.050, FLOOR + .3224), (BUCKET - .2325, 0., FLOOR + .3225), (BUCKET - .2320, .050, FLOOR + .3224)], .0095, BLACK, fine(lv, 16, 8, 5))
        for y in (-1, 1):
            B.cyl(kit, .013, .007, (BUCKET + .012, y * .1688, FLOOR + .300), YELLOW, lv=lv, rot=(90, 0, 0), w=.0015, name="bail ear", lo=16)
    lean = math.atan2((.306 - .261) / 2., .262 - .046)
    for y in (-1, 1):
        # Black print on both long sides, on the slope of the wall.
        half = .1305 + (.142 - .046) * math.tan(lean) + .0006
        out = Matrix.Translation((BUCKET - .012, y * half, FLOOR + .142)) @ Matrix.Rotation(0. if y < 0 else math.pi, 4, "Z") @ Matrix.Rotation(math.pi / 2. + lean, 4, "X")
        if lv < 2: words(kit, "bucket print", "CAUTION", .050, out, BLACK, lv, 1.04)


def wringer(kit, lv):
    """A side press that hangs on the lip: a slotted hopper, the plate that moves in it, a housing for the gears and a lever."""
    x, low = BUCKET + .078, FLOOR + .262
    at = (x, 0.)
    outer = [(.132, .196, .022, 0.), (.146, .210, .028, .010), (.176, .232, .034, .090), (.206, .252, .040, .172), (.224, .270, .044, .176), (.226, .272, .045, .188), (.218, .264, .042, .192),
             (.200, .246, .036, .192), (.196, .242, .034, .186), (.170, .222, .030, .100), (.150, .204, .024, .030)]
    if lv == 2: outer = [outer[k] for k in (0, 3, 5, 7, 10)]
    loft(kit, "wringer", [ring(w, d, r, low + z, lv, at) for w, d, r, z in outer], YELLOW)
    if lv < 2:
        # Slots that let the water out. On the outside they are only dark lines.
        for end in (-1, 1):
            lean = math.atan2((.206 - .146) / 2., .162)
            for k in range(-4, 5):
                part = B.box(kit, (.0012, .0085, .104), (0., 0., 0.), BLACK, w=.0004, lv=1, name="wringer slot")
                part.matrix_world = Matrix.Translation((x + end * (.0878 + .0002), k * .0205, low + .090)) @ Matrix.Rotation(end * lean, 4, "Y")
        for side in (-1, 1):
            # Hooks over the bucket's lip.
            B.box(kit, (.120, .034, .010), (x, side * .1505, FLOOR + .318), YELLOW, w=.003, lv=lv, name="wringer hook")
            B.box(kit, (.120, .008, .042), (x, side * .1715, FLOOR + .302), YELLOW, w=.003, lv=lv, name="wringer hook lip")
        # The press plate and its ribs, half way down the hopper.
        plate = Matrix.Translation((x + .034, 0., low + .118)) @ Matrix.Rotation(math.radians(24.), 4, "Y")
        part = B.box(kit, (.010, .196, .128), (0., 0., 0.), YELLOW, w=.003, lv=lv, name="press plate")
        part.matrix_world = plate
        for k in range(-3, 4):
            part = B.box(kit, (.008, .006, .112), (0., 0., 0.), YELLOW, w=.002, lv=lv, name="press rib")
            part.matrix_world = plate @ Matrix.Translation((-.008, k * .028, 0.))
    # The housing, and a steel lever that ends in a grip.
    y = .1450
    rows = [[Vector((p.x + x + .012, y + out, p.y + low + .128)) for p in ring(.094 - 2 * inset, .118 - 2 * inset, max(.030 - inset, .008), 0., lv)]
            for inset, out in ((.0, -.010), (.0, .021), (.003, .0255), (.010, .0275))]
    loft(kit, "gear housing", rows, YELLOW)
    foot = Vector((x + .012, y + .030, low + .128))
    top = Vector((x + .118, y + .036, low + .512))
    pipe(kit, "lever", curve([foot, foot + Vector((.004, .008, .030)), foot + Vector((.034, .010, .150)), top], fine(lv, 6, 3, 1)), .0095, STEEL, fine(lv, 16, 8, 5))
    way = (top - foot).normalized()
    pipe(kit, "lever grip", [top - way * .118, top - way * .110, top - way * .060, top - way * .004, top + way * .008, top + way * .012],
         lambda t: .0145 if .1 < t < .9 else .0125, BLACK, fine(lv, 18, 8, 5))
    if lv < 2:
        B.cyl(kit, .017, .010, (foot.x, foot.y + .002, foot.z), STEEL, lv=lv, rot=(90, 0, 0), w=.0015, name="lever pivot", lo=16)


def mop(kit, lv):
    """A wet string mop, dropped into the press: its strings hang over the edge that faces the end of the cart."""
    dice = random.Random(1990)
    head = Vector((BUCKET + .050, .012, FLOOR + .512))
    rest = Vector((X0 - .012, .152, 1.396))
    way = (rest - head).normalized()
    pipe(kit, "mop handle", [head + way * .030, head + way * .034, rest - way * .010, rest - way * .003, rest], lambda t: .0122 if .1 < t < .9 else .0104 if t < .1 or t > .99 else .0118, WOOD,
         fine(lv, 20, 9, 5))
    pipe(kit, "mop socket", [head - way * .006, head + way * .004, head + way * .070, head + way * .082], lambda t: .0165 if t < .9 else .0145, BLACK, fine(lv, 18, 9, 5))
    across = Vector((-.10, 1., 0.)).normalized()
    turn = Matrix.Translation(head) @ Matrix((across, way.cross(across).normalized(), way)).transposed().to_4x4()
    part = B.box(kit, (.150, .036, .030), (0., 0., 0.), BLACK, w=.006, lv=lv, name="mop clamp")
    part.matrix_world = turn @ Matrix.Translation((0., 0., -.010))
    lip = BUCKET + .078 - .1125             # the hopper's edge
    count = fine(lv, 64, 26, 9)
    for k in range(count):
        t = (k + .5) / count
        y = head.y + .072 * (2. * t - 1.) + dice.gauss(0., .004)
        lay = dice.random()                 # 0 lies under the others
        rise = .012 + .026 * lay
        spread = 1.22 + dice.gauss(0., .10)
        if dice.random() < .72:
            # Over the edge and down into the bucket.
            end = FLOOR + .262 - .010 * dice.random() - (.085 * dice.random() if dice.random() < .3 else 0.)
            line = [head + Vector((-.004, y - head.y, -.018)), (head.x - .045, head.y + (y - head.y) * 1.08, head.z - .010 + rise * .6),
                    (lip + .012, head.y + (y - head.y) * spread, FLOOR + .462 + rise), (lip - .018 - .012 * lay, head.y + (y - head.y) * (spread + .06), FLOOR + .430 + rise * .5),
                    (lip - .024 - .014 * lay + dice.gauss(0., .003), head.y + (y - head.y) * (spread + .10) + dice.gauss(0., .005), FLOOR + .352),
                    (lip - .020 - .016 * lay + dice.gauss(0., .005), head.y + (y - head.y) * (spread + .10) + dice.gauss(0., .008), end)]
        else:
            # Down into the press.
            line = [head + Vector((0., y - head.y, -.018)), (head.x - .026 + dice.gauss(0., .010), y + dice.gauss(0., .006), FLOOR + .462), (head.x - .020 + dice.gauss(0., .014), y, FLOOR + .400),
                    (head.x + dice.gauss(0., .014), y, FLOOR + .345)]
        thick = fine(lv, .0036, .0056, .0098) * (1. + dice.gauss(0., .10))
        pipe(kit, "mop strand", curve(line, fine(lv, 3, 2, 1)), lambda s, thick=thick: thick * (.92 + .16 * math.sin(9. * s)), COTTON, fine(lv, 5, 4, 3), caps=lv == 0)


# ---------------------------------------------------------------- the bag and what is on the cart
def bag(kit, lv):
    """Vinyl on a hoop: pleats where it hangs, folds where it sags, and a cuff that is not cut to one length."""
    around, down = fine(lv, 84, 36, 14), fine(lv, 28, 12, 6)
    cx, a0, b0, top, low = X1 + .172, .143, .226, DECK + .702, DECK + .040
    for y in (-b0 + .034, b0 - .034):
        pipe(kit, "bag hoop arm", [(X1 - .006, y, top), (cx - a0 + .004, y, top)], .0065, STEEL, fine(lv, 12, 6, 4))

    def skin(t, v, out):
        """v is 0 at the hoop, 1 at the bottom. out: metres off the skin."""
        c, s = math.cos(t), math.sin(t)
        power = 2. / 5.2                    # a box with soft corners
        full = 1. + .035 * math.sin(math.pi * min(v * 1.15, 1.))
        close = 1. if v < .86 else math.sqrt(max(0., 1. - ((v - .86) / .14) ** 2)) * .86 + .14 * (1. - v) / .14
        x = a0 * full * close * math.copysign(abs(c) ** power, c)
        y = b0 * full * close * math.copysign(abs(s) ** power, s)
        z = top - (top - low) * v
        away = Vector((x / a0 ** 2, y / b0 ** 2, 0.))
        away = away.normalized() if away.length > 1e-6 else Vector((0., 0., -1.))
        pleat = .0042 * math.exp(-v * 5.5) * math.sin(t * 23. + 2.3 * math.sin(t * 3.)) if lv < 2 else 0.
        p = Vector((c * 2.1, s * 2.1, v * 2.4))
        fold = .0100 * noise.noise(p * 1.35 + Vector((3.1, 7.7, 1.3))) + .0050 * noise.noise(Vector((c * 4.4, s * 4.4, v * 9.0 + 3. * c))) if lv < 2 else 0.
        deep = .35 + .65 * min(1., v * 3.)
        return Vector((cx + x, y, z)) + away * (pleat + fold * deep * close - .006 + out)

    turns = [2. * math.pi * k / around for k in range(around)]
    rings = [[skin(t, -.012 + 1.006 * j / down, 0.) for t in turns] for j in range(down + 1)]
    loft(kit, "bag", rings, BAG, start=False)
    if lv == 2: return
    # Over the hoop: from inside, round the wire, down to an uneven hem.
    hem = [.088 + .030 * noise.noise(Vector((math.cos(t) * 1.6, math.sin(t) * 1.6, 5.))) + .006 * math.sin(t * 11.) for t in turns]
    cuff = [[skin(t, .10, -.010) for t in turns], [skin(t, .0, -.0075) + Vector((0., 0., .003)) for t in turns], [skin(t, .0, -.0035) + Vector((0., 0., .0085)) for t in turns],
            [skin(t, .0, .003) + Vector((0., 0., .0105)) for t in turns], [skin(t, .0, .0095) + Vector((0., 0., .0075)) for t in turns], [skin(t, .010, .0125) for t in turns],
            [skin(t, .034, .0095) for t in turns]]
    for part in (.35, .7, 1.):
        cuff.append([skin(t, part * h / (top - low) + .034, .0070 + .0045 * noise.noise(Vector((math.cos(t) * 3.4, math.sin(t) * 3.4, part * 2.)))) for t, h in zip(turns, hem)])
    loft(kit, "bag cuff", cuff, BAG, start=False, end=False)
    # What lies in it: paper, thrown in by the handful.
    dice = random.Random(12)
    for k in range(fine(lv, 7, 4, 0)):
        ball = bmesh.new()
        bmesh.ops.create_icosphere(ball, subdivisions=fine(lv, 3, 2, 1) if k < 3 else 2, radius=dice.uniform(.034, .052))
        shift = Vector((dice.uniform(-9, 9), dice.uniform(-9, 9), k))
        for v in ball.verts:
            v.co *= 1. + .34 * noise.noise(v.co * 34. + shift) - .10 * abs(noise.noise(v.co * 80. + shift))
        place = Vector((cx + dice.uniform(-.080, .080), dice.uniform(-.155, .155), top - .082 + dice.uniform(-.012, .010)))
        ball.transform(Matrix.Translation(place))
        kit._new_object("waste paper", ball, PAPER, "metres", "xz")
    mesh = bmesh.new()
    mesh.faces.new([mesh.verts.new(Vector((p.x, p.y, top - .098))) for p in cuff[0]])
    bmesh.ops.triangulate(mesh, faces=mesh.faces)
    kit._new_object("bag inside", mesh, BLACK, "metres", "xz")


def bottle(kit, lv, x, y, turn, full):
    """A trigger bottle with a paper label round it."""
    base = DECK + .764
    count = fine(lv, 36, 16, 8)
    def turned(name, profile, slot):
        rows = [[Vector((x + r * math.cos(a), y + r * math.sin(a), base + z)) for a in (2. * math.pi * k / count for k in range(count))] for r, z in profile]
        loft(kit, name, rows, slot)
    turned("spray bottle", [(.032, 0.), (.0365, .002), (.0385, .007), (.0385, .018), (.0372, .022), (.0372, .118), (.0385, .122), (.0380, .132), (.0335, .150), (.0240, .168), (.0150, .180), (.0135, .186), (.0135, .194)], CLEAR)
    turned("bottle label", [(.0374, .028), (.0377, .0285), (.0377, .1115), (.0374, .112)], PAPER)
    turned("label stripe", [(.0376, .074), (.03785, .0745), (.03785, .1075), (.0376, .108)], YELLOW if full else BLACK)
    turned("label line", [(.0376, .040), (.03785, .0403), (.03785, .0437), (.0376, .044)], BLACK)
    turned("bottle collar", [(.0150, .186), (.0172, .188), (.0172, .204), (.0150, .206)], BLACK)
    place = Matrix.Translation((x, y, base)) @ Matrix.Rotation(turn, 4, "Z")
    if lv == 2: return
    # The head: body, nozzle and the trigger that curves under it.
    for size, at, lean, name in (((.056, .022, .026), (-.008, 0., .219), 0., "trigger head"), ((.014, .0150, .0150), (-.042, 0., .222), 0., "trigger nozzle"),
                                 ((.030, .018, .010), (.026, 0., .226), 14., "trigger back")):
        part = B.box(kit, size, (0., 0., 0.), BLACK, w=.0035, lv=lv, name=name)
        part.matrix_world = place @ Matrix.Translation(at) @ Matrix.Rotation(math.radians(lean), 4, "Y")
    pipe(kit, "trigger", [place @ Vector(p) for p in curve([(-.022, 0., .208), (-.034, 0., .194), (-.036, 0., .176), (-.043, 0., .160)], fine(lv, 4, 2, 1))], .0042, BLACK, fine(lv, 8, 5, 4))


def things(kit, lv):
    """On the tray and the shelves: two bottles, a rag, rolls of paper and a jug."""
    middle = (X0 + X1) / 2
    bottle(kit, lv, middle + .075, -.118, math.radians(28.), True)
    bottle(kit, lv, middle - .060, .042, math.radians(-64.), False)
    if lv == 2: return
    count = fine(lv, 40, 18, 8)
    for x, y, tall in ((.118, .168, .226), (.250, .150, .226), (.135, -.178, .226)):
        z = DECK + .371
        rows = [[Vector((x + r * math.cos(a), y + r * math.sin(a), z + h)) for a in (2. * math.pi * k / count for k in range(count))]
                for r, h in ((.020, .004), (.054, 0.), (.0560, .002), (.0560, tall - .002), (.054, tall), (.0205, tall), (.0200, tall - .004), (.0200, tall - .050))]
        loft(kit, "paper roll", rows, PAPER)
    x, y, z = .150, .150, DECK + .031
    rows = [[Vector((p.x, p.y, z + h)) for p in ring(w, w, r, 0., lv, (x, y))] for w, r, h in
            ((.128, .030, 0.), (.142, .034, .006), (.146, .036, .020), (.146, .036, .150), (.138, .040, .172), (.100, .040, .204), (.058, .028, .226), (.040, .019, .238), (.040, .019, .262), (.036, .017, .265))]
    loft(kit, "jug", rows, CLEAR)
    B.cyl(kit, .0215, .020, (x, y, z + .272), YELLOW, lv=lv, w=.002, name="jug cap", lo=20)
    # A rag over the push handle.
    bar = Vector((X0 - .062, .176, DECK + .725))
    wide, steps = fine(lv, 12, 6, 0), fine(lv, 26, 12, 0)
    mesh, rows = bmesh.new(), []
    for j in range(steps + 1):
        s = j / steps
        row = []
        for i in range(wide + 1):
            u = i / wide - .5
            wave = .010 * noise.noise(Vector((u * 5., s * 4., 2.))) + .006 * math.sin(u * 17. + 3. * s)
            if s < .44: p = Vector((-.0165 - .010 * (.44 - s) + wave * (.44 - s) * 2.2, 0., -(.44 - s) * .42))
            elif s < .56:
                a = math.pi * (s - .44) / .12
                p = Vector((-.0165 * math.cos(a), 0., .0165 * math.sin(a)))
            else: p = Vector((.0165 + .006 * (s - .56) + wave * (s - .56) * 1.6, 0., -(s - .56) * .30))
            row.append(mesh.verts.new(bar + p + Vector((0., u * (.120 + .018 * noise.noise(Vector((s * 3., 9., 0.)))), 0.))))
        rows.append(row)
    for a, b in zip(rows, rows[1:]):
        for i in range(wide):
            mesh.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
    kit._new_object("rag", mesh, COTTON, "metres", "xz").modifiers.new("thick", "SOLIDIFY").thickness = .0022


def floor_sign(kit, lv):
    """A folding sign, shut, hung by its own handle on the push handle."""
    place = Matrix.Translation((X0 - .0885, -.062, DECK + .748)) @ Matrix.Rotation(math.radians(2.2), 4, "X") @ Matrix.Rotation(math.radians(-1.6), 4, "Y")
    tall, wide_top, wide_low = .600, .196, .270
    def leaf(shift, thick, name):
        rows = []
        for inset, out in ((.004, 0.), (0., .003), (0., thick - .003), (.004, thick)) if lv < 2 else ((0., 0.), (0., thick)):
            points = []
            for p in ring(1., 1., .10, 0., lv, side=(3, 2, 1)):
                h = .5 - p.y                       # 0 on top, 1 at the feet
                wide = wide_top + (wide_low - wide_top) * h - 2 * inset
                points.append(Vector((shift - out, p.x * wide, -inset - h * (tall - 2 * inset))))
            rows.append(points)
        loft(kit, name, rows, YELLOW, turn=place)
    leaf(0., .0115, "sign front")
    leaf(.0135, .0115, "sign back")
    # The slot one carries it by, and black print on the side one sees.
    print_ = place @ Matrix.Translation((-.0120, 0., 0.)) @ Matrix(((0., 0., -1., 0.), (-1., 0., 0., 0.), (0., 1., 0., 0.), (0., 0., 0., 1.)))
    slot = [Vector((p.x, p.y, .0001)) for p in ring(.094, .024, .0119, 0., lv)]
    mesh = bmesh.new()
    mesh.faces.new([mesh.verts.new(print_ @ (p + Vector((0., -.034, 0.)))) for p in slot])
    kit._new_object("sign slot", mesh, BLACK, "metres", "xz")
    words(kit, "sign print", "CAUTION", .040, print_ @ Matrix.Translation((0., -.092, .0002)), BLACK, lv, 1.02)
    words(kit, "sign print", "WET\nFLOOR", .066, print_ @ Matrix.Translation((0., -.475, .0002)), BLACK, lv, 1.)
    # A warning triangle.
    mesh = bmesh.new()
    big, small = [Vector((.092 * math.cos(math.radians(a)), .092 * math.sin(math.radians(a)) - .262, .0002)) for a in (90., 210., 330.)], []
    small = [Vector((.066 * math.cos(math.radians(a)), .066 * math.sin(math.radians(a)) - .262, .0002)) for a in (90., 210., 330.)]
    outside, inside = [mesh.verts.new(print_ @ p) for p in big], [mesh.verts.new(print_ @ p) for p in small]
    for k in range(3): mesh.faces.new((outside[k], outside[(k + 1) % 3], inside[(k + 1) % 3], inside[k]))
    kit._new_object("sign triangle", mesh, BLACK, "metres", "xz")
    words(kit, "sign mark", "!", .094, print_ @ Matrix.Translation((0., -.268, .0002)), BLACK, lv)


def level(kit, lv):
    for part in (platform, body, wheels, bucket, wringer, mop, bag, things, floor_sign): part(kit, lv)


def build(kit):
    for slot, colour, rough, metal in ((PAPER, (.80, .79, .74), .9, 0.), (WOOD, (.45, .30, .16), .5, 0.), (STEEL, (.62, .63, .63), .45, 1.), (COTTON, (.58, .55, .47), .95, 0.)):
        kitlib.register_slot(slot, colour, rough, metal)
    B.levels(kit, level)
    kit.collider((0., 0., .485), (unity.L, unity.W, .97))
    kit.tag("run", "run_b", "obstacle")
    B.lod_meta(kit, (4., 12., 0.), unity.BUDGET)
