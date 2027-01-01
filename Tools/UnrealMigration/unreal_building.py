"""What an electrician put on the walls and ceilings of an office of about 1988, for the Unreal build only: receptacles behind plates of urea
or stainless steel, switches, telephone and data jacks, and the room sensor.

The plates are domed at the rim and flat in the middle, the device stands in its opening with a gap round it, its slots have walls of the
device's own plastic and brass at the bottom, and every screw has a countersink. Sizes, screw seats and the points where a plug goes in are
Unity's (Tools/Blender/frontrooms_kit/assets/outlet_*.py), because FrontRoomsWallFixtureVisuals.cpp mounts screws, chargers and conduit by
them. It also gives the plate and the device their colours by the names Prop_Thermoset.. and Prop_NylonIvory, so those stay.

Blender axes: -y is the room, z up, the origin on the wall behind the plate's middle (floor boxes: on the floor).
"""
import importlib
import math
import sys

import bmesh
import bpy

import unreal_shapes as s
from unreal_shapes import block, hole, opening, rounded, tell
from unreal_wear import TOUCHED, VENT, use, worn

import kitlib

MODELS = {"outlet_duplex": ("Kit_OutletDuplex", "ABC"), "outlet_duplex_steel": ("Kit_OutletDuplex_Steel", "A"), "outlet_duplex20": ("Kit_OutletDuplex20", "A"),
          "outlet_duplex_jumbo": ("Kit_OutletDuplex_Jumbo", "A"), "outlet_duplex_cracked": ("Kit_OutletDuplex_Cracked", "A"), "outlet_screw": ("Kit_OutletScrew", "A"),
          "outlet_blank": ("Kit_OutletBlank", "A"), "outlet_toggle1": ("Kit_OutletToggle1", "A"), "outlet_toggle2": ("Kit_OutletToggle2", "A"),
          "outlet_jack_phone": ("Kit_JackPhone", "A"), "outlet_jack_data": ("Kit_JackData", "A"), "outlet_jack_bnc": ("Kit_JackBNC", "A"), "outlet_jack_f": ("Kit_JackF", "A"),
          "outlet_bare": ("Kit_OutletBare", "A"), "outlet_handy_box": ("Kit_OutletHandyBox", "A"), "outlet_jack_phone4": ("Kit_JackPhone4Prong", "A"),
          "outlet_floorbox": ("Kit_FloorBoxTombstone", "A"), "outlet_floorbox2": ("Kit_FloorBoxTombstone2", "A"), "ceiling_sensor": ("Kit_CeilingSensor", "A")}
SMOOTH_ANGLE, REFINE = 38., False
SLOTS, VARIANTS = {}, {}

PLATE, DEVICE, DARK, BRASS, STEEL = "Prop_ThermosetIvory", "Prop_NylonIvory", "Prop_PlasticBlack", "Prop_Brass", "Prop_Aluminium"
W, H, FIELD = .0698, .1143, .0055
PITCH, PROUD = .01945, .0010            # the two faces above and below the middle, and how far they stand out of the plate
WALL = s.front(0.)
# How a urea plate falls to the wall: metres in from the outline, metres above the wall.
DOME = ((.0040, .0055), (.0026, .0052), (.0014, .0044), (.0005, .0028), (0., 0.))
DOME_FAR = ((.0040, .0055), (.0014, .0042), (0., 0.))
FOLD = ((.0015, .0047), (.00090, .00455), (.00044, .0042), (.00010, .0036), (0., .0030), (0., 0.))
FOLD_FAR = ((.0015, .0047), (.0003, .0039), (0., 0.))


class Body(s.Body):
    """Blender fills an outline wrongly when its points lie a tenth of a millimetre apart, so it gets these in millimetres."""

    def fill(self, outline, holes, plane, out=0.):
        if callable(outline): return super().fill(outline, holes, plane, out)
        large = lambda points: [(u * 1000., v * 1000.) for u, v in points]
        super().fill(large(outline), [large(h) for h in holes], lambda u, v, w=0.: plane(u * .001, v * .001, w), out)
        # Three corners in one line give a triangle of nothing: turn the edges between the faces until there is none.
        if any(face.calc_area() < 1e-11 for face in self.last):
            own = set(self.last)
            between = [edge for edge in {e for face in own for e in face.edges} if len(edge.link_faces) == 2 and own.issuperset(edge.link_faces)]
            turned = bmesh.ops.beautify_fill(self.mesh, faces=self.last, edges=between, method="AREA")["geom"]
            self.last = list({face for face in [f for f in self.last if f.is_valid] + [g for g in turned if isinstance(g, bmesh.types.BMFace)]})
        return self


def finishes():
    for name, colour, rough in ((PLATE, (.74, .68, .52), .28), (DEVICE, (.76, .71, .58), .42)): kitlib.register_slot(name, colour, rough)


def flats(radius, half, steps, at=(0., 0.)):
    """Round with a flat above and below, as receptacles are. A function of how much larger."""
    def outline(more):
        r, h = radius + more, half + more
        a = math.asin(h / r)
        arc = [-a + 2. * a * k / steps for k in range(steps + 1)]
        return [(at[0] + r * math.cos(t), at[1] + r * math.sin(t)) for t in arc] + [(at[0] - r * math.cos(t), at[1] - r * math.sin(t)) for t in arc]
    return outline


def into(outline):
    """The same outline as a function of how far inside it."""
    return lambda d: outline(-d)


def earth(at, steps):
    """The ground pin's hole: a U, round below, with upright sides and flat towards the blades."""
    def outline(more):
        r, top, cut = .0025 + more, .0020 + more, .0004
        low = [(r * math.cos(a), r * math.sin(a)) for a in (math.pi * (1. + k / steps) for k in range(steps + 1))]
        return [(at[0] + u, at[1] + v) for u, v in low + [(r, top - cut), (r - cut, top), (cut - r, top), (-r, top - cut)]]
    return outline


def tee(at, height):
    """The 20 ampere neutral: a blade slot with an arm to the left."""
    def outline(more):
        w, h, arm, reach = .0010 + more, height / 2. + more, .0010 + more, .0064 - .0010 + more
        pts = [(w, -h), (w, h), (-w, h), (-w, arm), (-reach, arm), (-reach, -arm), (-w, -arm), (-w, -h)]
        return [(at[0] + u, at[1] + v) for u, v in pts]
    return outline


# ---------------------------------------------------------------- plates
def plate(kit, lv, lods, openings=(), screws=(), size=(W, H), profile=None, slot=PLATE, seat=0., chip=False):
    """openings: outlines (functions of how much larger) that the device looks out of. Returns the height of its flat middle."""
    w, h = size
    round_, corner = ((4, 2, 1)[lv], .0020 if slot == PLATE else .0012)
    profile = profile or ((DOME, DOME_FAR, DOME_FAR) if slot == PLATE else (FOLD, FOLD_FAR, FOLD_FAR))[lv]
    top = profile[0][1]
    outline = lambda d: rounded(w - 2. * d, h - 2. * d, corner + d * .6, round_)
    body = Body()
    body.rings([[WALL(u, v, out) for u, v in outline(d)] for d, out in profile])
    holes = []
    for what in openings:
        if lv == 0:
            # The edge is broken by a hair and the wall goes back to the hollow behind.
            body.rings([[WALL(u, v, out) for u, v in what(more)] for more, out in ((.0005, top), (.00015, top - .00015), (0., top - .0005), (0., top - .0026))], inward=True)
            holes.append(lambda d, what=what: what(.0005 + d))
        else:
            if lv == 1: body.rings([[WALL(u, v, out) for u, v in what(0.)] for out in (top, top - .0020)], inward=True)
            holes.append(lambda d, what=what: what(d))
    for at in screws:
        if lv: continue
        # As wide as the head of Kit_OutletScrew (3.3 mm), which the game hangs in it a hair above the plate.
        sink = lambda more, at=at: s.circle(.0033 + more, 16, at)
        body.rings([[WALL(u, v, out) for u, v in s.circle(r, 16, at)] for r, out in ((.0034, top), (.0033, top - .0001), (.0019, top - .0016), (.0018, top - .0030))], inward=True)
        holes.append(lambda d, sink=sink: sink(.0001 + d))
        Body().fill(s.circle(.0018, 8, at), [], WALL, top - .0030).made(kit, "screw bore", DARK, lods, wear=False)
    edge = profile[0][0]
    if lv == 0: body.fill(lambda d: outline(edge + d), holes, WALL, top)
    else: body.fill(outline(edge), [o(0.) for o in holes], WALL, top)
    if chip: broken(body)
    body.made(kit, "plate", slot, lods, number=.37, wear=lv == 0)
    if lv == 1:
        # Near by every screw is a model of its own, turned as the map says; from here its slot is thinner than a pixel, so the head is enough.
        for at in screws:
            ring = lambda r, out: [WALL(u, v, out) for u, v in s.circle(r, 10, at)]
            Body().rings([ring(.0012, top + .0008), ring(.0033, top + .0001)]).fill(s.circle(.0012, 10, at), [], WALL, top + .0008).made(kit, "screw head", slot, lods, number=.37, wear=False)
    return top


def broken(body):
    """A corner knocked off: urea breaks like glass, in shells."""
    import bmesh
    from mathutils import Vector
    for point, way in (((.0318, 0., -.0533), (.80, .10, -.60)), ((.0330, 0., -.0505), (.95, -.25, -.20)), ((.0288, 0., -.0553), (.28, -.22, -.94))):
        mesh = body.mesh
        cut = bmesh.ops.bisect_plane(mesh, geom=mesh.verts[:] + mesh.edges[:] + mesh.faces[:], plane_co=Vector(point), plane_no=Vector(way).normalized(), clear_outer=True)
        edges = [e for e in cut["geom_cut"] if isinstance(e, bmesh.types.BMEdge) and len(e.link_faces) == 1]
        if edges:
            bmesh.ops.holes_fill(mesh, edges=edges, sides=0)


# ---------------------------------------------------------------- the receptacle
def receptacle(kit, lv, lods, top, form="A", twenty=False, plane=WALL, turn=0., slots=(DEVICE, DARK, BRASS)):
    """Two faces. A has flat faces; on B the slots lie in a groove that leads the plug; C is an older one with cushioned faces."""
    skin, dark, brass = slots
    out = top + PROUD
    for side, z in (("upper", PITCH), ("lower", -PITCH)):
        at = (0., z)
        outline = into(flats(.01625, .0139, (10, 6, 3)[lv], at))
        neutral, hot, ground = (-.00635, z + .0030), (.00635, z + .0030), (0., z - .0089)
        if lv == 2:
            Body().fill(outline(0.), [], plane, top + .0005).made(kit, "device face", skin, lods, number=.61, wear=False)
            marks = Body()
            for x, y, w, h in ((*neutral, .0022, .0088), (*hot, .0022, .0072), (*ground, .0046, .0046)): marks.fill([(x - w / 2., y - h / 2.), (x + w / 2., y - h / 2.), (x + w / 2., y + h / 2.), (x - w / 2., y + h / 2.)], [], plane, top + .0009)
            marks.made(kit, "slots", dark, lods, wear=False)
            continue
        edge = {"A": .0006, "B": .0008, "C": .0016}[form]
        body = Body()
        if lv == 0:
            body.rings(s.bevel(plane, outline, edge, 3 if form == "C" else 2, out) + [[plane(u, v, top - .0025) for u, v in outline(0.)]])
        else: body.rings([[plane(u, v, out) for u, v in outline(edge * .7)], [plane(u, v, out - edge * .8) for u, v in outline(0.)], [plane(u, v, top - .0015) for u, v in outline(0.)]])
        blades = [tee(neutral, .0085) if twenty else hole(.0020, .0085, .0003, 1, neutral), hole(.0020, .0070, .0003, 1, hot), earth(ground, 8 if lv == 0 else 5)]
        if lv == 1:
            body.fill(outline(edge * .7), [], plane, out)
            marks = Body()
            for what in blades: marks.fill(what(0.), [], plane, out + .0002)
            marks.made(kit, "slots", dark, lods, wear=False)
            body.made(kit, "device face", skin, lods, number=.61, wear=False)
            continue
        level, rim = out, []
        if form == "B":
            # The groove: everything inside it lies half a millimetre lower.
            dip = lambda d: [(at[0] + u, at[1] + v) for u, v in rounded(.0207 - 2. * d, .0221 - 2. * d, .0035, 3, (0., -.00175))]
            body.rings([[plane(u, v, o) for u, v in dip(d)] for d, o in ((0., out), (.0007, out - .0006))], inward=True)
            rim, level = [lambda d: dip(-d)], out - .0006
        # Nothing casts a shadow into a fixture, so the dark begins right behind the lip.
        holes = [opening(kit, "slot", body, plane, what, .0011, 1, .00018, None, lods, level) for what in blades]
        ground_ = Body()
        for what in blades: ground_.fill(what(0.), [], plane, level - .0011)
        ground_.made(kit, "slots", dark, lods, wear=False)
        if form == "B":
            body.fill(lambda d: outline(edge + d), rim, plane, out)
            body.fill(lambda d: dip(.0007 + d), holes, plane, level)
        else: body.fill(lambda d: outline(edge + d), holes, plane, out)
        body.made(kit, "device face", skin, lods, number=.61, kind=TOUCHED)
        # Brass leaves that grip the blades, far down in the dark.
        leaves = Body()
        for x, y in (neutral, hot):
            for d in (-.00065, .00065): leaves.fill([(x + d - .00022, y - .0026), (x + d + .00022, y - .0026), (x + d + .00022, y + .0026), (x + d - .00022, y + .0026)], [], plane, level - .00105)
        leaves.made(kit, "contacts", brass, lods, wear=False)


def behind(kit, lv, lods, outline, top, plane=WALL):
    """The dark between a device and its plate."""
    if lv < 2: Body().fill(outline, [], plane, top - (.0024 if lv == 0 else .0014)).made(kit, "gap", DARK, lods, wear=False)


def duplex(name, form="A", size=(W, H), slot=PLATE, profile=None, twenty=False, cracked=False):
    def build(kit):
        finishes()
        use(kit)
        data = s.dress(kit, name)
        for lv in (0, 1, 2):
            lods = str(lv)
            steps = (10, 6, 3)[lv]
            rooms = [flats(.01665, .0143, steps, (0., z)) for z in (PITCH, -PITCH)] if lv < 2 else []
            lines = profile[lv] if profile else None
            top = plate(kit, lv, lods, rooms, ((0., 0.),), size, lines, slot, chip=cracked)
            for what in rooms: behind(kit, lv, lods, what(.0003), top)
            receptacle(kit, lv, lods, top, form, twenty)
            if cracked: split(kit, lv, lods, top)
        s.fits(kit, data, .0006)
    return build


JUMBO = tuple(tuple((d * 1.25, 0. if out == 0. else out + .0009) for d, out in line) for line in (DOME, DOME_FAR, DOME_FAR))
STEPPED = ((.0018, -.0036), (.0061, -.0029), (.0102, -.0050), (.0162, -.0042), (.0219, -.0066), (.0268, -.0058), (.0309, -.0078))


def split(kit, lv, lods, top):
    """Somebody turned the screw too far: a crack from its hole to the edge, and a hair of a step along it."""
    if lv == 2: return
    width = .00016 if lv == 0 else .00026
    line = [(x, z) for x, z in STEPPED]
    dark = Body()
    dark.fill([(x, z - width * (.5 + k % 2)) for k, (x, z) in enumerate(line)] + [(x, z + width) for x, z in line[::-1]], [], WALL, top + .00005)
    rows = [(.0309, top), (.0322, top - .00022), (.0332, top - .00076), (.03395, top - .0017), (.03445, top - .0029), (.0349, top - .0046), (.0349, 0.)]
    way = [[dark.mesh.verts.new(WALL(x + .00005, -.0078 - .10 * (x - .0309) + d, out + .00005)) for d in (-width, width)] for x, out in rows]
    for a, b in zip(way, way[1:]): dark.mesh.faces.new((a[0], b[0], b[1], a[1]))
    dark.made(kit, "crack", DARK, lods, wear=False)


build_OutletDuplex, build_OutletDuplex__B, build_OutletDuplex__C = (duplex("Kit_OutletDuplex", form) for form in "ABC")
build_OutletDuplex_Steel = duplex("Kit_OutletDuplex_Steel", "B", slot=STEEL)
build_OutletDuplex20 = duplex("Kit_OutletDuplex20", "A", twenty=True)
build_OutletDuplex_Jumbo = duplex("Kit_OutletDuplex_Jumbo", "A", (.0889, .1334), profile=JUMBO)
build_OutletDuplex_Cracked = duplex("Kit_OutletDuplex_Cracked", "C", cracked=True)


def build_OutletScrew(kit):
    """A number 6 oval head, painted like its plate, with a slot that a screwdriver has used. The origin is the seat."""
    finishes()
    use(kit)
    data = s.dress(kit, "Kit_OutletScrew")
    body, sides, half, deep_at = Body(), 28, .0004, .0002
    dome = lambda r: .0010 * (1. - (r / .0033) ** 2) ** .75 if r < .0033 else 0.
    # Two halves of an oval head with a slot between them.
    for side in (1, -1):
        rows = []
        for r in (.0033, .0030, .0023, .0013):
            a0 = math.asin(half / r)
            arc = [a0 + (math.pi - 2. * a0) * k / (sides // 2) for k in range(sides // 2 + 1)]
            rows.append([body.mesh.verts.new(WALL(side * r * math.cos(a), side * r * math.sin(a), dome(r))) for a in arc])
        for low, high in zip(rows, rows[1:]):
            for i in range(len(low) - 1): body.mesh.faces.new((low[i], low[i + 1], high[i + 1], high[i]))
        body.mesh.faces.new(rows[-1])
        ends = [row[0] for row in rows] + [row[-1] for row in rows[::-1]]
        inner = [v for v in ends if -v.co.y > deep_at]
        floor = [body.mesh.verts.new(WALL(v.co.x, side * half, deep_at)) for v in inner]
        for i in range(len(inner) - 1): body.mesh.faces.new((inner[i], inner[i + 1], floor[i + 1], floor[i]))
        for end, foot in ((inner[0], floor[0]), (inner[-1], floor[-1])):
            rim = next(v for v in (ends[0], ends[-1]) if (v.co.x > 0.) == (end.co.x > 0.))
            body.mesh.faces.new((rim, end, foot))
    body.made(kit, "screw head", PLATE, "0", number=.37, wear=False)
    # The bottom of the slot runs out into the rim of the head at both ends.
    bottom = Body()
    rows = [[bottom.mesh.verts.new(WALL(x, v, out)) for v in (-half, half)] for x, out in ((-.00327, 0.), (-.00299, deep_at), (.00299, deep_at), (.00327, 0.))]
    for a, b in zip(rows, rows[1:]): bottom.mesh.faces.new((a[0], b[0], b[1], a[1]))
    bottom.made(kit, "screw slot", PLATE, "0", number=.37, wear=False)
    s.fits(kit, data, .0004)


def build_OutletBlank(kit):
    finishes()
    use(kit)
    data = s.dress(kit, "Kit_OutletBlank")
    for lv in (0, 1, 2): plate(kit, lv, str(lv), (), ((0., .04165), (0., -.04165)))
    s.fits(kit, data, .0009)


def toggles(name, gangs, width):
    def build(kit):
        finishes()
        use(kit)
        data = s.dress(kit, name)
        for lv in (0, 1, 2):
            lods = str(lv)
            rooms = [hole(.0103, .0238, .0010, 2 if lv == 0 else 1, (x, 0.)) for x in gangs]
            top = plate(kit, lv, lods, rooms if lv < 2 else (), [(x, z) for x in gangs for z in (.03015, -.03015)], (width, H))
            for x in gangs:
                room = hole(.0103, .0238, .0010, 1, (x, 0.))
                behind(kit, lv, lods, room(.0003), top)
                # The switch itself: a face that lies a little lower, a slot, and the handle that comes out of it on a round neck.
                if lv < 2:
                    body, slot = Body(), hole(.0082, .0116, .0012, 2 if lv == 0 else 1, (x, .0008))
                    face = lambda d: rounded(.0097 - 2. * d, .0232 - 2. * d, .0008, 2 if lv == 0 else 1, (x, 0.))
                    low = top - .0006
                    body.rings([[WALL(u, v, low) for u, v in face(.0003)], [WALL(u, v, low - .0003) for u, v in face(0.)], [WALL(u, v, low - .0016) for u, v in face(0.)]])
                    well = opening(kit, "switch well", body, WALL, slot, .0032, 1, .0003 if lv == 0 else .0002, DARK, lods, low)
                    body.fill(lambda d: face(.0003 + d), [well], WALL, low)
                    body.made(kit, "switch face", DEVICE, lods, number=.61, wear=lv == 0)
                else: Body().fill(hole(.0082, .0116, .001, 1, (x, .0008))(0.), [], WALL, top + .0003).made(kit, "switch well", DARK, lods, wear=False)
                lean = math.radians(32.)
                n = (5, 2, 1)[lv]
                def ring(w, h, r, at):
                    c, k = math.cos(lean), math.sin(lean)
                    return [WALL(u, v * c + at * k, .0032 + at * c - v * k) for u, v in rounded(w, h, r, n, (x, 0.))]
                neck = [(.0060, .0040, .0020, .0168), (.0051, .0031, .0015, .01755)] if lv < 2 else [(.0058, .0038, .0016, .0172)]
                line = neck[::-1] + ([(.0064, .0043, .0021, .0158), (.0067, .0045, .0021, .0120), (.0070, .0048, .0021, .0050), (.0072, .0050, .0021, 0.)] if lv == 0 else [(.0072, .0050, .0018, 0.)])
                body = Body().rings([ring(*r) for r in line])
                body.mesh.verts.ensure_lookup_table()
                body.mesh.faces.new(body.mesh.verts[:4 * (n + 1)])
                body.made(kit, "toggle", DEVICE, lods, TOUCHED, .61, wear=False)
        s.fits(kit, data, .0012)
    return build


build_OutletToggle1, build_OutletToggle2 = toggles("Kit_OutletToggle1", (0.,), W), toggles("Kit_OutletToggle2", (-.023, .023), .1159)


def build_JackPhone(kit):
    """One modular jack: the plug's cavity with a notch for its latch below and four springs above."""
    finishes()
    use(kit)
    data = s.dress(kit, "Kit_JackPhone")
    def cavity(more):
        w, t, b, n, nb = .00495 + more, .0034 + more, .0034 + more, .0016 + more, .0052 + more
        return [(w, -b), (w, t), (-w, t), (-w, -b), (-n, -b), (-n, -nb), (n, -nb), (n, -b)]
    for lv in (0, 1, 2):
        lods = str(lv)
        rooms = [hole(.0140, .0140, .0010, 2 if lv == 0 else 1, (0., 0.))]
        top = plate(kit, lv, lods, rooms if lv < 2 else (), ((0., .04165), (0., -.04165)))
        behind(kit, lv, lods, rooms[0](.0003), top)
        if lv == 2:
            Body().fill(rounded(.0134, .0134, .001, 1), [], WALL, top + .0003).made(kit, "jack", DEVICE, lods, number=.61, wear=False)
            Body().fill(cavity(0.), [], WALL, top + .0006).made(kit, "jack cavity", DARK, lods, wear=False)
            continue
        low, body = top - .0003, Body()
        face = lambda d: rounded(.0134 - 2. * d, .0134 - 2. * d, .0008, 1)
        body.rings([[WALL(u, v, low) for u, v in face(.0003)], [WALL(u, v, low - .0003) for u, v in face(0.)], [WALL(u, v, low - .0016) for u, v in face(0.)]])
        well = opening(kit, "jack cavity", body, WALL, cavity, .0049, 1, .0003 if lv == 0 else .0002, DARK, lods, low)
        body.fill(lambda d: face(.0003 + d), [well], WALL, low)
        body.made(kit, "jack", DEVICE, lods, number=.61, wear=lv == 0)
        springs = Body()
        for k in range(4):
            x, r = -.0015 + .0010 * k, .00022
            a = [springs.mesh.verts.new(WALL(x + i * r, .0032, low - .0007)) for i in (-1, 1)] + [springs.mesh.verts.new(WALL(x + i * r, -.0002, low - .0044)) for i in (1, -1)]
            springs.mesh.faces.new(a)
        springs.made(kit, "jack springs", BRASS, lods, wear=False)
    s.fits(kit, data, .0009)


def settled(kit, far=1.):
    """Flat faces stay flat next to their round edges: the last step before the export weighs the corners' normals by the size of the faces.
    Unity's scripts did that to their parts, and gen_unreal_props.py loses it when it sorts the faces by finish.
    far: how much of Unity's nearest level the second one keeps, where the levels are made by thinning."""
    before = kit.make_lods

    def made(ratios=None):
        before(tuple(r * far for r in ratios) if ratios else ratios)
        for obj in [kit.object] + list(kit.lods.values()):
            bpy.ops.object.select_all(action="DESELECT")
            obj.select_set(True)
            bpy.context.view_layer.objects.active = obj
            if obj.data.has_custom_normals:
                # Marking edges by their angle does nothing for a mesh that brings normals, so finish() left square edges round.
                bpy.ops.mesh.customdata_custom_splitnormals_clear()
                obj.data.set_sharp_from_angle(angle=math.radians(getattr(kit, "smooth_angle", 35.)))
            weigh = obj.modifiers.new("weigh", "WEIGHTED_NORMAL")
            weigh.mode, weigh.weight, weigh.keep_sharp = "FACE_AREA", 50, True
            bpy.ops.object.modifier_apply(modifier=weigh.name)

    kit.make_lods = made


def unity(kit, script, without=(), far=1.):
    """Unity's own model without some of its parts, with the channels that the used finishes read."""
    settled(kit, far)
    module = importlib.import_module(script)
    # The reception's doors have a glass of their own, and its name stays behind in the module that all doors share.
    shared = sys.modules.get("interact_door_lite_common")
    if shared: shared.GLASS_SLOT = "Glass_WiredBalanced" if script.startswith("rc_") else "Glass_Wired"
    module.build(kit)
    for part in list(kit.parts):
        name, lods = part.name.split(".")[0], str(part.get("fr_lods", "0"))
        if name in without or "*" in without and "0" in lods:
            kit.parts.remove(part)
            bpy.data.objects.remove(part)
        else: tell(part, lods, number=.37 if "plate" in name else .61, wear=False)


def connector(name, script):
    """A jack whose plug sits on a blank plate: the connector is Unity's, turned from a drawing; the plate is ours."""
    def build(kit):
        finishes()
        use(kit)
        unity(kit, script, ("plate", "plate screw bores", "plate lod1", "screw slots lod1", "plate lod2", "screw slots lod2"))
        for lv in (0, 1, 2): plate(kit, lv, str(lv), (), ((0., .04165), (0., -.04165)))
    return build


build_JackData, build_JackBNC, build_JackF = connector("Kit_JackData", "outlet_jack_data"), connector("Kit_JackBNC", "outlet_jack_bnc"), connector("Kit_JackF", "outlet_jack_f")


def as_drawn(script):
    def build(kit):
        finishes()
        use(kit)
        unity(kit, script)
    return build


# A receptacle without its plate, the surface box on its conduit and the old four prong block are drawn from the real parts in Unity already.
build_OutletBare, build_OutletHandyBox, build_JackPhone4Prong = as_drawn("outlet_bare"), as_drawn("outlet_handy_box"), as_drawn("outlet_jack_phone4")


# ---------------------------------------------------------------- the fitting on the carpet
def tombstone(name, size, inset, zc, sides):
    """A cast aluminium service fitting over a floor duct: a flange on the carpet, a housing that leans in a little as castings do, and in
    each face a cover of its own with the receptacle on its side."""
    w, d, h = size
    def build(kit):
        finishes()
        use(kit)
        data = s.dress(kit, name)
        hw, hd = w / 2. - inset, d / 2. - inset
        for lv in (0, 1, 2):
            lods = str(lv)
            n, arc, edge = (5, 3, 1)[lv], (6, 4, 2)[lv], (3, 2, 1)[lv]
            floor = s.top(0.)
            base = lambda k: rounded(w - 2. * k, d - 2. * k, .0080 - k, n)
            lines = ((.0038, .0024), (.0030, .0020), (.0009, .0019), (.0002, .0014), (0., .0007), (0., 0.)) if lv == 0 else ((.0038, .0020), (.0006, .0018), (0., 0.))
            Body().rings([[floor(u, v, out) for u, v in base(k)] for k, out in lines]).made(kit, "flange", STEEL, lods, number=.15, wear=False)
            def outline(k, y):
                # Seen from the front: straight at the foot, round shoulders, a little narrower at the top.
                lean = lambda z: hw - k - .0012 * z / h
                r, top = .0160 - k, h - k
                pts = [(lean(0.), .0010)]
                pts += [(lean(top - r) - r + r * math.cos(a), top - r + r * math.sin(a)) for a in (math.pi / 2. * j / arc for j in range(arc + 1))]
                return [s.Vector((x, y, z)) for x, z in pts] + [s.Vector((-x, y, z)) for x, z in pts[::-1]]
            body, round_ = Body(), .0050
            rows = [outline(round_ * (1. - math.sin(a)), -hd + round_ * (1. - math.cos(a))) for a in (math.pi / 2. * j / edge for j in range(edge + 1))]
            rows += [outline(round_ * (1. - math.sin(a)), hd - round_ * (1. - math.cos(a))) for a in (math.pi / 2. * j / edge for j in range(edge, -1, -1))]
            body.rings(rows)
            for side in ("front", "back"):
                plane = s.front(-hd, 0., zc) if side == "front" else s.back(hd, 0., zc)
                ring = [(p.x if side == "front" else -p.x, p.z - zc) for p in (rows[0] if side == "front" else rows[-1])]
                if side == "back": ring = ring[::-1]
                if side not in sides or lv == 2:
                    body.fill(ring, [], plane)
                    if side not in sides: continue
                turned = lambda u, v, o=0., plane=plane: plane(-v, u, o)      # the receptacle lies on its side, its ground to the right
                cover = lambda k: rounded(.0440 - 2. * k, .0800 - 2. * k, max(.0030 - k, .0002), (3, 1, 1)[lv])
                if lv < 2:
                    flat = lambda k: [(-v, u) for u, v in cover(-k)]
                    body.rings([[plane(u, v, o) for u, v in flat(k)] for k, o in ((.0009, 0.), (.0005, -.0003), (.0005, -.0016))], inward=True)
                    body.fill(ring, [flat(.0009)], plane)
                    Body().fill(flat(.0005), [], plane, -.0016).made(kit, "cover gap", DARK, lods, wear=False)
                    rooms = [flats(.01665, .0143, (10, 6)[lv], (0., z)) for z in (PITCH, -PITCH)]
                    plate_, holes = Body(), []
                    plate_.rings([[turned(u, v, o) for u, v in cover(k)] for k, o in ((.0005, -.0001), (.0001, -.0004), (0., -.0016))])
                    for what in rooms:
                        plate_.rings([[turned(u, v, o) for u, v in what(more)] for more, o in ((.0003, -.0001), (0., -.0004), (0., -.0026))], inward=True)
                        holes.append(lambda k, what=what: what(.0003 + k))
                        Body().fill(what(.0003), [], turned, -.0024).made(kit, "gap", DARK, lods, wear=False)
                    plate_.fill(lambda k: cover(.0005 + k), holes, turned, -.0001)
                    plate_.made(kit, "cover", STEEL, lods, number=.44, wear=False)
                    receptacle(kit, lv, lods, 0., "B" if side == "front" else "A", plane=turned)
                    head = lambda r, o: [plane(u, v, o) for u, v in s.circle(r, (16, 8)[lv])]
                    Body().rings([head(.0014, .0009), head(.0026, .0006), head(.0033, -.0001)]).fill(s.circle(.0014, (16, 8)[lv]), [], plane, .0009).made(kit, "cover screw", STEEL, lods, number=.8, wear=False)
                    Body().fill([(-.0027, -.0012), (-.0024, -.0018), (.0027, .0012), (.0024, .0018)], [], plane, .00098).made(kit, "cover screw slot", DARK, lods, wear=False)
                else: receptacle(kit, 2, lods, 0., plane=turned)
            body.made(kit, "housing", STEEL, lods, number=.3, wear=False)
            if lv == 0:
                # Two screws hold the housing to its base.
                for plane, x in ((s.right(hw - .0003, 0., .0110), 1), (s.left(-hw + .0003, 0., .0110), -1)):
                    head = lambda r, o: [plane(u, v, o) for u, v in s.circle(r, 12)]
                    Body().rings([head(.0015, .0014), head(.0027, .0009), head(.0031, 0.)]).fill(s.circle(.0015, 12), [], plane, .0014).made(kit, "housing screw", STEEL, lods, number=.8, wear=False)
                    Body().fill([(-.0024, -.0004), (.0024, -.0004), (.0024, .0004), (-.0024, .0004)], [], plane, .00145).made(kit, "housing screw slot", DARK, lods, wear=False)
        s.fits(kit, data, .0015)
    return build


build_FloorBoxTombstone = tombstone("Kit_FloorBoxTombstone", (.1110, .0760, .0670), .0040, .0310, ("front",))
build_FloorBoxTombstone2 = tombstone("Kit_FloorBoxTombstone2", (.1270, .0860, .0760), .0040, .0340, ("front", "back"))


# ---------------------------------------------------------------- the room sensor
def build_CeilingSensor(kit):
    """A base on the ceiling tile and a cover that snaps over it: a shadow line between them, walls that lean in so that it left its mould, a
    smoked window in a frame of its own, slots with depth, the steady lamp in a collar, one screw and the notch where a screwdriver lifts the
    cover. A flat box and not a round head, and one lamp that never changes: Unity's design notes say why."""
    BODY, WINDOW, LAMP, RUBBER = worn("Prop_PlasticPutty"), "Prop_GlassCRT", "Prop_LEDGreen", "Prop_Rubber"
    use(kit)
    data = s.dress(kit, "Kit_CeilingSensor")
    down = lambda u, v, w=0.: s.Vector((u, -v, -w))                  # as one sees it from below
    for lv in (0, 1, 2):
        lods, n = str(lv), (5, 2, 1)[lv]
        line = lambda w, h, r: lambda d: rounded(w - 2. * d, h - 2. * d, max(r - d, .0004), n)
        ring = lambda what, d, out: [down(u, v, out) for u, v in what(d)]
        base, cover, face = line(.1200, .0720, .0040), line(.1150, .0670, .0060), line(.1076, .0596, .0060)
        # The base: a tray with a rolled rim.
        mouth = [down(u, v, .0032) for u, v in rounded(.1126, .0646, .0052, n)]
        tray = Body().rings([mouth, ring(base, .0012, .0032), ring(base, .0004, .0029), ring(base, 0., .0021), ring(base, 0., 0.)] if lv == 0 else [mouth, ring(base, .0006, .0032), ring(base, 0., 0.)])
        tray.made(kit, "base", BODY, lods, number=.22, wear=lv < 2)
        if lv < 2: Body().rings([ring(cover, .0009, .0052), ring(cover, .0009, .0030)]).made(kit, "shadow line", RUBBER, lods, wear=False)
        low = .0285
        shell = Body()
        curve = (4, 2, 1)[lv]
        rings = [ring(face, .0032 * (1. - math.sin(a)), low - .0032 * (1. - math.cos(a))) for a in (math.pi / 2. * k / curve for k in range(curve + 1))]
        rings += [ring(cover, 0., .0052)] + ([ring(cover, .0012, .0048)] if lv < 2 else [ring(cover, 0., .0030)])
        shell.rings(rings)
        at = (-.0150, 0.)
        window = hole(.0560, .0210, .0030, (3, 1, 1)[lv], at)
        lamp = lambda more: s.circle(.0028 + more, (16, 8, 6)[lv], (.0385, .0120))
        screw = lambda more: s.circle(.0036 + more, (16, 8, 6)[lv], (.0385, -.0150))
        slots = [hole(.0016, .0240, .0008, (2, 1, 1)[lv], (.0190 + .0036 * k, -.0015)) for k in range(4)]
        wells = []
        if lv < 2:
            wells.append(opening(kit, "window well", shell, down, window, .0030, lv, .0007, None, lods, low))
            wells += [opening(kit, "vent", shell, down, what, .0028, lv, .0003, RUBBER, lods, low, kind=VENT) for what in slots]
        if lv == 0:
            wells.append(opening(kit, "lamp collar", shell, down, lamp, .0009, 0, .0004, BODY, lods, low))
            wells.append(opening(kit, "screw well", shell, down, screw, .0016, 0, .0004, RUBBER, lods, low))
        if lv < 2: shell.fill(lambda d: face(.0032 + d), wells, down, low)
        else: shell.fill(face(.0032), [], down, low)
        shell.made(kit, "cover", BODY, lods, number=.58, wear=lv < 2)
        # The window: smoked plastic, a shallow arch across its width, with ribs moulded behind it.
        arch, steps, r = Body(), (10, 6, 2)[lv], .0100
        rows = []
        for i in range(steps + 1):
            a = math.pi * i / steps
            v, out = -r * math.cos(a), low - .0016 + .0046 * math.sin(a) ** .8 if lv < 2 else low + .0002 + .0028 * math.sin(a)
            rows.append([arch.mesh.verts.new(down(at[0] + u, v, out)) for u in (-.0272, .0272)])
        for a, b in zip(rows, rows[1:]): arch.mesh.faces.new((a[0], a[1], b[1], b[0]))
        for side in (0, 1):
            end = [row[side] for row in rows]
            arch.mesh.faces.new(end[::-1] if side else end)
        import bmesh
        bmesh.ops.recalc_face_normals(arch.mesh, faces=arch.mesh.faces[:])
        arch.made(kit, "window", WINDOW, lods, wear=False)
        if lv < 2:
            Body().fill(window(.0002), [], down, low - .0029).made(kit, "window floor", RUBBER, lods, wear=False)
            bulb = Body().rings([[down(u, v, low + out) for u, v in s.circle(r_, (12, 6)[lv], (.0385, .0120))] for r_, out in (((.0008, .0006), (.0015, .0002), (.0018, -.0009)) if lv == 0 else ((.0008, .0006), (.0018, .0001)))])
            bulb.fill(s.circle(.0008, (12, 6)[lv], (.0385, .0120)), [], down, low + .0006).made(kit, "lamp", LAMP, lods, wear=False)
        if lv == 0:
            head = lambda r_, out: [down(u, v, out) for u, v in s.circle(r_, 16, (.0385, -.0150))]
            Body().rings([head(.0018, low - .0002), head(.0028, low - .0006), head(.0031, low - .0012)]).fill(s.circle(.0018, 16, (.0385, -.0150)), [], down, low - .0002).made(kit, "cover screw", BODY, lods, number=.9, wear=False)
            for turn in (.35, .35 + math.pi / 2.):
                c, k = math.cos(turn), math.sin(turn)
                Body().fill([(.0385 + i * .0019 * c - j * .0003 * k, -.0150 + i * .0019 * k + j * .0003 * c) for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))], [], down, low - .0001).made(kit, "cover screw slot", RUBBER, lods, wear=False)
            # Where the cover comes off.
            for x in (-.0300, .0300):
                plane = lambda u, v, w=0., x=x: s.Vector((x + u, -.0338 - w, -.0063 - v))
                Body().fill(rounded(.0090, .0016, .0005, 1), [], plane, .0001).made(kit, "notch", RUBBER, lods, wear=False)
    s.fits(kit, data, .0010)
