"""Smaller things of the building for the Unreal build only: the closer on a door, the wedge under it, a bollard, a borrowed light, and the
raised floor of the machine room.

Where something of the game hangs on a model it keeps its place: the closer's spindle carries the arm (FrontRoomsStairDoorHardware.cpp), the
raised floor's panels lie on a grid of 600. Sizes are Unity's (interact_door_closer_body.py, structures_door_wedge.py, structures_bollard.py,
interior_window.py, structures_access_floor_*.py).

Blender axes: -y is the room, z up.
"""
import math
import random

import kitlib
import unreal_shapes as s
from unreal_building import Body, settled
from unreal_building_doors import screw
from unreal_building_services import bends, reach, ribbon, turned
from unreal_shapes import Vector, rounded, tell
from unreal_wear import use, worn

MODELS = {"interact_door_closer_body": ("Kit_DoorCloser_Body", "A"), "structures_door_wedge": ("Kit_DoorWedge", "A"), "structures_bollard": ("Kit_Bollard", "A"),
          "interior_window": ("Kit_InteriorWindow", "A"), "structures_access_floor_panel": ("Kit_AccessFloorPanel_600", "A"),
          "structures_access_floor_pedestal": ("Kit_AccessFloorPedestal", "A"), "run_corner_guard": ("Kit_CornerGuard_1200", "A")}
SMOOTH_ANGLE, REFINE = 36., False
SLOTS, VARIANTS = {}, {}
DARK, CHROME, GALV = "Prop_PlasticBlack", "Prop_Chrome", "RunB_GalvSteel"
for _name, _colour, _rough in ((GALV, (.60, .61, .60), .42), ("Prop_SafetyYellow", (.69, .46, .03), .5), ("Plenum_Dark", (.03, .03, .03), .9), ("Prop_AccessFloor", (.55, .54, .50), .5)): kitlib.register_slot(_name, _colour, _rough)


def outward(part):
    import bmesh
    mesh = bmesh.new()
    mesh.from_mesh(part.data)
    bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces[:])
    mesh.to_mesh(part.data)
    mesh.free()
    return part


# ---------------------------------------------------------------- the closer
def build_DoorCloser_Body(kit):
    """A cast aluminium body of the class of 1960 to 1990: a tube for the spring, fatter where the pinion crosses it, a foot with four screws, a
    plug at each end, two valves, and the square spindle with its cap. Painted over with the frame, screws and all."""
    settled(kit)
    PAINT = "Prop_SteelBrown"
    data = s.dress(kit, "Kit_DoorCloser_Body")
    # Here +x is away from the hinge: Unity's part x is mirrored.
    spindle = (-.025, -.040)
    for lv in (0, 1, 2):
        lods, n = str(lv), (7, 4, 2)[lv]
        def section(x, grow):
            """The outline at x (up, out): a foot on the door, a waist, the round of the tube. At both ends the tube is thin and the foot stays
            wide, which leaves the lugs that the screws go through."""
            h, out = .0300 + .0022 * grow, .0475 + .0028 * grow
            thin = min(max((abs(x) - .0850) / .0150, 0.), 1.) if lv < 2 else 0.
            tall, r = (h - .0015) * (1. - thin) + .0192 * thin, .0165
            half = [(h + .0005, 0.), (h + .0005, .0070), (h - .0016, .0086), (tall + .0004, .0087), (tall, .0100)]
            half += [(tall - r + r * math.cos(a), out - r + r * math.sin(a)) for a in (math.pi / 2. * k / n for k in range(n + 1))]
            return [Vector((x, -o, u)) for u, o in [(-u, o) for u, o in half] + half[::-1]]
        bulge = lambda x: math.exp(-((x - spindle[0]) / .034) ** 4)
        xs = (-.1390, -.1380, -.1000, -.0950, -.0900, -.0850, -.0720, -.0620, -.0540, -.0250, .0040, .0120, .0220, .0850, .0900, .0950, .1000, .1380, .1390) if lv == 0 else (-.1390, -.1000, -.0850, -.0720, -.0540, .0040, .0220, .0850, .1000, .1390) if lv == 1 else (-.1390, .1390)
        body = Body()
        rows = []
        for x in xs:
            row = section(x, bulge(x))
            if lv == 0 and abs(abs(x) - .1390) < 1e-6: row = [Vector((x, p.y * .985, p.z * .985)) for p in row]
            rows.append([body.mesh.verts.new(p) for p in row])
        for a, b in zip(rows, rows[1:]):
            for i in range(len(a) - 1): body.mesh.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
        # The ends are hollow between the tube and the lugs, which a program that cuts up faces may bridge: so from side to side in strips.
        for row in (rows[0], rows[-1]):
            last = len(row) - 1
            for i in range(len(row) // 2 - 1): body.mesh.faces.new((row[i], row[i + 1], row[last - i - 1], row[last - i]))
        outward(body.made(kit, "body", PAINT, lods, wear=False))
        up = s.top(.0300, spindle[0], spindle[1])
        if lv == 2:
            stem = Body()
            turned(stem, up, [(.0001, .0172), (.0063, .0172), (.0063, 0.)], 6)
            outward(stem.made(kit, "spindle", CHROME, lods, wear=False))
            continue
        # The plugs: a hexagon socket at the spring's end, a slotted cap at the other.
        for sign in (1., -1.):
            end = (lambda u, v, w=0.: Vector((.1388 + w, u, v))) if sign > 0. else (lambda u, v, w=0.: Vector((-.1388 - w, -u, v)))
            at = (-.0240, 0.) if sign > 0. else (.0240, 0.)
            sides = (28, 12)[lv]
            ring = lambda r, w: [end(u, v, w) for u, v in s.circle(r, sides, at)]
            cap = Body().rings([ring(.0062, .0050), ring(.0165, .0050), ring(.0180, .0040), ring(.0182, .0006), ring(.0186, 0.)])
            cap.rings([ring(.0062, .0050), ring(.0060, .0015)], inward=True, close=True)
            cap.made(kit, "end plug", PAINT, lods, wear=False)
            if lv == 0:
                Body().fill([(at[0] + .0052 * math.cos(math.pi * k / 3.), at[1] + .0052 * math.sin(math.pi * k / 3.)) for k in range(6)], [], end, .0016).made(kit, "socket", DARK, lods, wear=False)
                # The valves for the speed of closing and latching: two slotted screws in the flat of the front, away from the pinion.
                if sign < 0.:
                    for k, x in enumerate((.0580, .0740)): screw(kit, s.front(-.0475), (x, 0.), .0034, .6 + k, CHROME, lods, high=.0008)
        # Four screws through the foot.
        front = s.front(-.0070)
        if lv == 0:
            for k, (x, z) in enumerate(((-.1190, .0249), (-.1190, -.0249), (.1190, .0249), (.1190, -.0249))):
                # They sit on flat bosses cast on the lugs.
                seat = Body()
                seat.rings([[front(u, v, w) for u, v in s.circle(r, 16, (x, z))] for r, w in ((.0046, .0022), (.0050, .0019), (.0052, -.0002))]).fill(s.circle(.0046, 16, (x, z)), [], front, .0022)
                seat.made(kit, "screw seat", PAINT, lods, wear=False)
                screw(kit, lambda u, v, w=0.: front(u, v, w + .0022), (x, z), .0039, .5 + 1.2 * k, PAINT, lods, high=.0016)
        # The pinion: a gland nut, the spindle with two flats for the arm, and the blind cap below.
        gland = Body()
        turned(gland, up, [(.0066, .0042), (.0090, .0042), (.0098, .0034), (.0098, -.0200)], (24, 12)[lv])
        outward(gland.made(kit, "gland", PAINT, lods, wear=False))
        stem = Body()
        turned(stem, up, [(.0001, .0174), (.0054, .0174), (.0063, .0164), (.0063, .0020)], (20, 10)[lv])
        outward(stem.made(kit, "spindle", CHROME, lods, wear=False))
        down = lambda u, v, w=0.: Vector((spindle[0] + u, spindle[1] - v, -.0300 - w))
        cap = Body()
        turned(cap, down, [(.0001, .0052), (.0060, .0050), (.0092, .0034), (.0098, .0010), (.0098, -.0200)], (20, 10)[lv])
        outward(cap.made(kit, "spindle cap", PAINT, lods, wear=False))
    s.fits(kit, data, .0035)


# ---------------------------------------------------------------- the wedge
def build_DoorWedge(kit):
    """Cut from a piece of trim on a band saw: no edge is quite straight, the thin end is crushed, and the heel took the hammer."""
    use(kit)
    s.dress(kit, "Kit_DoorWedge")
    OAK = worn("Prop_WoodOak")
    luck = random.Random(7)
    for lv in (0, 1, 2):
        lods = str(lv)
        rows, body = [], Body()
        cuts = (9, 4, 1)[lv]
        for k in range(cuts + 1):
            y = -.0745 + .149 * k / cuts
            high = .0030 + .0365 * (k / cuts) ** 1.02 + (0. if lv else luck.uniform(-.0002, .0002))
            half, e = .0240 + (0. if lv else luck.uniform(-.00015, .00015)), min(.0016, high * .3)
            if k == cuts: high -= .0012
            profile = [(-half, .0002), (-half, high - e), (-half + e * .35, high - e * .35), (-half + e, high), (half - e, high), (half - e * .35, high - e * .35), (half, high - e), (half, .0002)] if lv == 0 else [(-half, .0002), (-half, high), (half, high), (half, .0002)]
            rows.append([body.mesh.verts.new(Vector((x, y, z))) for x, z in profile])
        for a, b in zip(rows, rows[1:]):
            for i in range(len(a)): body.mesh.faces.new((a[i], a[(i + 1) % len(a)], b[(i + 1) % len(a)], b[i]))
        body.mesh.faces.new(rows[0])
        body.mesh.faces.new(rows[-1])
        # No frames along its edges: the sides taper to two millimetres and have no room for them.
        outward(body.made(kit, "wedge", OAK, lods, wear=False))
    reach(kit, "Kit_DoorWedge", .003)


# ---------------------------------------------------------------- the bollard
def build_Bollard(kit):
    """Six inch pipe set in the slab and filled: concrete rounded off by hand over its rim, painted over more than once, pushed in a little where
    a bumper met it, with a collar of sealant that has shrunk from the floor."""
    s.dress(kit, "Kit_Bollard")
    YELLOW, TAR = "Prop_SafetyYellow", "Plenum_Dark"
    for lv in (0, 1, 2):
        lods, sides = str(lv), (44, 20, 10)[lv]
        luck = random.Random(3)
        phase = [luck.uniform(0., 6.28) for _ in range(6)]
        dents = ((.52, 1.1, .0060, .11, .5), (.31, 3.9, .0038, .05, .35), (.74, 2.4, .0028, .06, .3))
        zs = [-.010, .004, .05, .15, .24, .28, .31, .34, .40, .46, .52, .58, .65, .71, .74, .78, .90, 1.02, 1.036] if lv == 0 else [-.010, .30, .52, .74, 1.036] if lv == 1 else [-.010, 1.036]
        body, rows = Body(), []
        def radius(a, z):
            r = .0838
            for at, way, deep, high, wide in dents:
                turn = math.atan2(math.sin(a - way), math.cos(a - way))
                r -= deep * math.exp(-((z - at) / high) ** 2 - (turn / wide) ** 2)
            return r
        line = [(z, None) for z in zs]
        for z, _ in line: rows.append([body.mesh.verts.new(Vector((radius(a, z) * math.cos(a), radius(a, z) * math.sin(a), z))) for a in (2. * math.pi * k / sides for k in range(sides))])
        # The rim of the pipe under the paint, then the crown of concrete, a little uneven.
        crown = ((1.0395, .0829), (1.0410, .0800), (1.0425, .0775), (1.0540, .0690), (1.0650, .0520), (1.0720, .0300), (1.0745, .0100)) if lv == 0 else ((1.0410, .0800), (1.0600, .0600), (1.0735, .0200)) if lv == 1 else ((1.0735, .0300),)
        for z, r in crown: rows.append([body.mesh.verts.new(Vector((r * math.cos(a), r * math.sin(a), z + (.0009 * math.sin(3. * a + phase[0]) + .0006 * math.sin(7. * a + phase[1])) * (1. if lv == 0 and z > 1.05 else 0.)))) for a in (2. * math.pi * k / sides for k in range(sides))])
        for a, b in zip(rows, rows[1:]):
            for i in range(sides): body.mesh.faces.new((a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i]))
        body.mesh.faces.new(rows[-1])
        outward(body.made(kit, "bollard", YELLOW, lods, wear=False))
        if lv < 2:
            ring, rows = Body(), []
            for r, z in ((.0836, .0060), (.0870, .0052), (.0915, .0030), (.0955, .0006)): rows.append([ring.mesh.verts.new(Vector(((r + .0014 * math.sin(5. * a + phase[2]) * (r > .09)) * math.cos(a), (r + .0014 * math.sin(4. * a + phase[3]) * (r > .09)) * math.sin(a), z))) for a in (2. * math.pi * k / sides for k in range(sides))])
            for a, b in zip(rows, rows[1:]):
                for i in range(sides): ring.mesh.faces.new((a[i], b[i], b[(i + 1) % sides], a[(i + 1) % sides]))
            outward(ring.made(kit, "sealant", TAR, lods, wear=False))
    reach(kit, "Kit_Bollard", .004)


# ---------------------------------------------------------------- the borrowed light
def build_InteriorWindow(kit):
    """A pressed steel frame in a partition: two returns, a rebate, snap-in beads that meet in the corners with a hair between them, screws every
    thirty centimetres, a gasket that creeps out at one corner, and a sill of folded sheet with welded ends."""
    settled(kit)
    use(kit)
    data = s.dress(kit, "Kit_InteriorWindow")
    STEEL, GLASS, RUBBER = worn("Prop_SteelBlack"), "Prop_GlassCRT", "Prop_Rubber"
    face = s.front(0., 0., .610)
    w, h = 2.400, 1.220
    frame = lambda d: [(w / 2. - d, -h / 2. + d), (w / 2. - d, h / 2. - d), (-w / 2. + d, h / 2. - d), (-w / 2. + d, -h / 2. + d)]
    line = [(0., -.0600), (0., .0222), (.0008, .0242), (.0028, .0250), (.0420, .0250), (.0440, .0242), (.0448, .0222), (.0448, .0120), (.0455, .0112), (.0500, .0110), (.0500, -.0230)]
    body = Body().rings([[face(u, v, o) for u, v in frame(d)] for d, o in line], inward=True)
    outward(body.made(kit, "frame", STEEL, "0"))
    glass = [(1.1500, -.5600), (1.1500, .5600), (-1.1500, .5600), (-1.1500, -.5600)]
    Body().fill(glass, [], face, -.0220).made(kit, "pane", GLASS, "0", wear=False)
    # The beads: four lengths, cut square and laid in, each with its own hair of a gap.
    inner = .0500
    for k, (way, size) in enumerate(((0, w), (1, h), (2, w), (3, h))):
        c, n = ((1, 0), (0, 1), (-1, 0), (0, -1))[k]
        off = (h if k % 2 == 0 else w) / 2. - inner
        reach_ = size / 2. - inner - (.0008 if k % 2 == 0 else .0172)
        bead, rows = Body(), []
        profile = [(0., -.0060), (0., -.0092), (.0012, -.0086), (.0130, -.0100), (.0156, -.0124), (.0160, -.0200)]
        for end in (-1., 1.): rows.append([bead.mesh.verts.new(face(end * reach_ * c + n * (off - d), end * reach_ * n - c * (off - d), o)) for d, o in profile])
        for i in range(len(profile) - 1): bead.mesh.faces.new((rows[0][i], rows[0][i + 1], rows[1][i + 1], rows[1][i]))
        for row in rows: bead.mesh.faces.new(row)
        outward(bead.made(kit, "bead", STEEL, "0", number=.2 + .17 * k))
        count = 8 if k % 2 == 0 else 4
        for j in range(count):
            a = reach_ * (2. * (j + .5) / count - 1.)
            screw(kit, lambda u, v, o=0., : face(u, v, o - .0095), (a * c + n * (off - .0068), a * n - c * (off - .0068)), .0030, .4 + 1.7 * j + k, STEEL, "0", 10, .0009)
        # Gasket between bead and glass; near one corner it has crept out.
        gum, rows = Body(), []
        for j in range(25):
            a = reach_ * (2. * j / 24. - 1.)
            creep = .0032 * math.exp(-((a + reach_ * .82) / .05) ** 2) if k == 1 else 0.
            rows.append([gum.mesh.verts.new(face(a * c + n * (off - d), a * n - c * (off - d), o)) for d, o in ((.0156, -.0170 + creep), (.0176 + creep, -.0168 + creep * .7), (.0184 + creep * 1.2, -.0218))])
        for a_, b_ in zip(rows, rows[1:]):
            for i in range(2): gum.mesh.faces.new((a_[i], a_[i + 1], b_[i + 1], b_[i]))
        outward(gum.made(kit, "gasket", RUBBER, "0", wear=False))
    # The sill: a folded nose with a drip edge, closed at its ends.
    sill, rows = Body(), []
    for x in (-1.2200, 1.2200): rows.append([sill.mesh.verts.new(Vector((x, y, z))) for y, z in ((-.0240, .0540), (-.0560, .0520), (-.0590, .0508), (-.0605, .0480), (-.0605, .0360), (-.0590, .0345), (-.0500, .0345), (-.0500, .0360), (-.0240, .0380))])
    for i in range(8): sill.mesh.faces.new((rows[0][i], rows[0][i + 1], rows[1][i + 1], rows[1][i]))
    for row in rows: sill.mesh.faces.new(row)
    outward(sill.made(kit, "sill", STEEL, "0"))
    # The mitres of the frame were welded and ground; the line still shows through the paint.
    seams = Body()
    from unreal_building_doors import strip
    for sx in (-1., 1.):
        for sy in (-1., 1.): strip(seams, face, [[(sx * (w / 2. - d) - k * sy * .0002, sy * (h / 2. - d) + k * sx * .0002, .0253) for k in (-1., 1.)] for d in (.0030, .0418)])
    seams.made(kit, "mitre", RUBBER, "0", wear=False)
    s.fits(kit, data, .003)


# ---------------------------------------------------------------- the raised floor
def build_AccessFloorPanel_600(kit):
    """A welded steel panel: a tile of high pressure laminate with a trim of black plastic round it, on a sheet, and below that a pan drawn into
    rows of cups, so that it is stiff and weighs fifteen kilos. Its underside shows when one is lifted."""
    settled(kit)
    import bmesh
    s.dress(kit, "Kit_AccessFloorPanel_600")
    TILE, EDGE = "Prop_AccessFloor", DARK
    up = s.top(0.)
    half = .2985
    for lv in (0, 1, 2):
        lods, n = str(lv), (2, 1, 1)[lv]
        line = lambda d: rounded(2. * (half - d), 2. * (half - d), max(.0015 - d, .0003), n)
        Body().rings([[up(u, v, w) for u, v in line(d)] for d, w in ((.0046, 0.), (.0046, -.0004))]).fill(line(.0046), [], up, 0.).made(kit, "tile", TILE, lods, wear=False)
        trim = Body().rings([[up(u, v, w) for u, v in line(d)] for d, w in (((.0046, -.0001), (.0008, -.0001), (.0002, -.0005), (0., -.0012), (0., -.0200), (.0016, -.0206)) if lv == 0 else ((.0046, -.0001), (.0003, -.0002), (0., -.0200)))])
        trim.made(kit, "trim", EDGE, lods, wear=False)
        down = lambda u, v, w=0.: Vector((u, -v, -.0200 - w))
        pan = Body()
        flat = lambda d: rounded(2. * (half - .0016 - d), 2. * (half - .0016 - d), .0020, n)
        cups = []
        if lv == 0:
            count, pitch = 8, .0660
            for i in range(count):
                for j in range(count):
                    at = (pitch * (i - (count - 1) / 2.), pitch * (j - (count - 1) / 2.))
                    if abs(at[0]) > .2 and abs(at[1]) > .2: continue
                    ring = lambda r, k_, at=at: s.circle(r, k_, at)
                    pan.rings([[down(u, v, w) for u, v in ring(r, 10)] for r, w in ((.0135, .0118), (.0165, .0104), (.0235, .0006), (.0255, 0.))], close=False)
                    pan.fill(ring(.0135, 10), [], down, .0118)
                    cups.append(ring(.0255, 10))
        pan.fill(flat(0.), cups, down)
        pan.made(kit, "pan", GALV, lods, wear=False)
        if lv < 2:
            # The corners rest on the pedestals' heads.
            for sx in (-1., 1.):
                for sy in (-1., 1.):
                    at = (sx * .2690, sy * .2690)
                    seat = lambda d: rounded(.0500 - 2. * d, .0500 - 2. * d, .0060, n, at)
                    Body().rings([[down(u, v, w) for u, v in seat(d)] for d, w in ((.0040, .0125), (.0015, .0115), (0., 0.))]).fill(seat(.0040), [], down, .0125).made(kit, "corner seat", GALV, lods, wear=False)
    reach(kit, "Kit_AccessFloorPanel_600", .002)


def build_AccessFloorPedestal(kit):
    """The foot under each corner: a pressed plate glued to the slab, a square-ended tube, a threaded rod with a levelling nut that locks into
    notches, and a cast head with four lugs and a pad."""
    settled(kit)
    s.dress(kit, "Kit_AccessFloorPedestal")
    for lv in (0, 1, 2):
        lods, sides = str(lv), (22, 12, 6)[lv]
        floor = s.top(-.300)
        line = lambda d: rounded(.1000 - 2. * d, .1000 - 2. * d, .0080, (3, 1, 1)[lv])
        # The plate is dished up to the tube.
        plate = Body().rings([[floor(u, v, w) for u, v in line(d)] for d, w in (((.0080, .0030), (.0012, .0028), (0., .0018), (0., 0.)) if lv == 0 else ((.0010, .0028), (0., 0.)))])
        inner = .0080 if lv == 0 else .0010
        plate.fill(line(inner), [s.circle(.0240, 20)] if lv == 0 else [], floor, .0030 if lv == 0 else .0028)
        if lv == 0: plate.rings([[floor(u, v, w) for u, v in s.circle(r, 20)] for r, w in ((.0112, .0085), (.0150, .0070), (.0240, .0030))])
        plate.made(kit, "foot", GALV, lods, wear=False)
        up = s.top(0.)
        tube = Body()
        turned(tube, up, [(.0084, -.1270), (.0108, -.1270), (.0110, -.1276), (.0110, -.2960)] if lv == 0 else [(.0110, -.1270), (.0110, -.2980)], sides)
        outward(tube.made(kit, "tube", GALV, lods, wear=False))
        rod = Body()
        if lv == 0:
            wave = []
            for k in range(17): wave += [(.0080, -.0480 - .0040 * k), (.0070, -.0500 - .0040 * k)]
            turned(rod, up, wave + [(.0080, -.1160)], 14)
        else: turned(rod, up, [(.0078, -.0400), (.0078, -.1250)], sides)
        outward(rod.made(kit, "threaded rod", GALV, lods, wear=False))
        # The nut, with its skirt over the tube.
        nut = Body()
        corner = lambda r, w: [up(r * math.cos(math.pi * k / 3.), r * math.sin(math.pi * k / 3.), w) for k in range(6)]
        rows = [[nut.mesh.verts.new(p) for p in corner(r, w)] for r, w in (((.0080, -.1150), (.0122, -.1150), (.0138, -.1162), (.0138, -.1248), (.0128, -.1262)) if lv == 0 else ((.0080, -.1150), (.0138, -.1156), (.0138, -.1262)))]
        for a, b in zip(rows, rows[1:]):
            for i in range(6): nut.mesh.faces.new((a[i], a[(i + 1) % 6], b[(i + 1) % 6], b[i]))
        outward(nut.made(kit, "levelling nut", GALV, lods, wear=False))
        # The head: a cross of ribs under a plate.
        top_ = lambda d: rounded(.0750 - 2. * d, .0750 - 2. * d, .0070, (3, 1, 1)[lv])
        Body().rings([[up(u, v, w) for u, v in top_(d)] for d, w in (((.0006, -.0335), (0., -.0342), (0., -.0372), (.0010, -.0380), (.0250, -.0480), (.0295, -.0484)) if lv == 0 else ((0., -.0335), (0., -.0378), (.0290, -.0480)))]).fill(top_(.0006 if lv == 0 else 0.), [], up, -.0335).made(kit, "head", GALV, lods, wear=False)
        pad = lambda d: rounded(.0690 - 2. * d, .0690 - 2. * d, .0050, (2, 1, 1)[lv])
        Body().rings([[up(u, v, w) for u, v in pad(d)] for d, w in ((.0004, -.0316), (0., -.0320), (0., -.0336))]).fill(pad(.0004), [], up, -.0316).made(kit, "pad", DARK, lods, wear=False)
    reach(kit, "Kit_AccessFloorPedestal", .002)


# ---------------------------------------------------------------- the corner guard
def build_CornerGuard_1200(kit):
    """A sheet of stainless folded round the corner of a wall: a round nose, edges turned to the paint, its ends cut with round corners, screws
    with cupped heads down both legs, and the dents of carts at their height. The origin is the corner of the wall; the legs run to +x and +y."""
    settled(kit)
    data = s.dress(kit, "Kit_CornerGuard_1200")
    STEEL = "Prop_Aluminium"
    leg, high, thick = .0378, 1.200, .0012
    for lv in (0, 1, 2):
        lods, n = str(lv), (6, 3, 1)[lv]
        r = .0062
        # Across the sheet from one free edge round the nose to the other: (x, y), on its outer face.
        nose = [(-thick + r - r * math.sin(a), -thick + r - r * math.cos(a)) for a in (math.pi / 2. * k / n for k in range(n + 1))]
        line = [(leg, 0.), (leg - .0004, -thick * .8), (leg - .0016, -thick)] + nose + [(-thick, leg - .0016), (-thick * .8, leg - .0004), (0., leg)]
        knocks = ((.215, .0016, .030), (.345, .0024, .022), (.805, .0019, .026)) if lv == 0 else ()
        stations = sorted({0., .004, high - .004, high} | {min(high, max(0., z + d)) for z, _, w in knocks for d in (-2. * w, -w, -w * .4, 0., w * .4, w, 2. * w)}) if lv == 0 else [0., high]
        body, rows = Body(), []
        for z in stations:
            push = sum(deep * math.exp(-((z - at) / wide) ** 2) for at, deep, wide in knocks)
            row = []
            for x, y in line:
                near = math.exp(-((x + y + 2. * thick) / .0100) ** 2)             # the nose takes the blow
                cut = .0060 * max(0., (max(x, y) - (leg - .006)) / .006) ** 2 * (1. if z < .002 or z > high - .002 else 0.)
                row.append(body.mesh.verts.new(Vector((x + push * near * .7, y + push * near * .7, min(max(z, cut), high - cut)))))
            rows.append(row)
        for a, b in zip(rows, rows[1:]):
            for i in range(len(line) - 1):
                face = body.mesh.faces.new((a[i], b[i], b[i + 1], a[i + 1]))
                face.normal_update()
                if face.normal.dot(Vector((-1., -1., 0.))) < -.02: face.normal_flip()
        body.made(kit, "guard", STEEL, lods, wear=False)
        if lv: continue
        for k, z in enumerate((.040, .320, .600, .880, 1.160)):
            for j, plane in enumerate((s.front(-thick), s.left(-thick))):
                at = (.0235, z) if j == 0 else (-.0235, z)
                cup = Body().rings([[plane(u, v, o) for u, v in s.circle(r_, 16, at)] for r_, o in ((.0036, .0008), (.0050, .0009), (.0060, 0.))])
                cup.made(kit, "cup washer", STEEL, lods, wear=False)
                screw(kit, lambda u, v, o=0., plane=plane: plane(u, v, o + .0006), at, .0036, .7 + 1.3 * k + j, STEEL, lods, 12, .0008)
    s.fits(kit, data, .0025)
