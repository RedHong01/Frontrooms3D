"""The partitions of the office, for the Unreal build only: systems furniture of about 1985 the way it was put together. A steel frame with
a slotted strip at each side, boards wrapped in cloth that sit in it with a dark gap all round, a cap that snaps on and has a moulded plug at
each end, a cover over the wires along the floor, and posts with a cover strip in every side.

Unity's sizes, collision and anchors stay (Tools/Blender/frontrooms_kit/assets/{cubicle_panel,panel_post,_struct_office}.py), so the pieces
still meet where they met. Blender axes: -y is the front, z up, the origin on the floor.
"""
import math
import random

import bmesh
from mathutils import Vector

import unreal_shapes as s
from unreal_computers import paper
from unreal_shapes import Body, block, rounded, tell
from unreal_wear import NOTE, PAGE, TOUCHED, own, use, worn

MODELS = {"cubicle_panel_short": ("Kit_CubiclePanelShort", "ABCD"), "cubicle_panel": ("Kit_CubiclePanel", "AB"), "cubicle_panel_tall": ("Kit_CubiclePanelTall", "AB"),
          "outlet_panel_powered": ("Kit_CubiclePanel_Powered", "AB"), "panel_post": ("Kit_PanelPost", "A"), "panel_post_tall": ("Kit_PanelPostTall", "A"),
          "structures_panel_freestanding_1350": ("Kit_PanelFreestanding_1350", "AB"), "structures_panel_freestanding_1650": ("Kit_PanelFreestanding_1650", "AB"),
          "structures_panel_freestanding_2160": ("Kit_PanelFreestanding_2160", "A"),
          "structures_cubicle_panel_1350": ("Kit_CubiclePanel_1350", "AB"), "structures_cubicle_panel_2160": ("Kit_CubiclePanel_2160", "A"),
          "structures_cubicle_panel_short_1350": ("Kit_CubiclePanelShort_1350", "AB"), "structures_cubicle_panel_short_2160": ("Kit_CubiclePanelShort_2160", "A"),
          "structures_panel_post_1350": ("Kit_PanelPost_1350", "A"), "structures_panel_post_2160": ("Kit_PanelPost_2160", "A")}
SMOOTH_ANGLE, REFINE = 32.0, False

DEEP, CAP, LAP = .032, .026, .008               # half the thickness, the cap's height, how far it laps over the frame
BASE, COVER = .020, .120                        # the cover of the wires: its lower and its upper edge
STILE, STRIP, GAP = .030, .018, .0025           # from the end inwards: the folded stile, the strip with slots, the gap round the cloth
PITCH, SLOT = .0254, (.0042, .0140)             # inch by inch
MEMO, LETTER = (.170, .220), (.216, .279)


def bar(kit, name, slot, rings, lods, kind=None, wear=True, number=None, rims=()):
    """A solid from ring to ring, closed at both ends. rims: (ring, points, near, near), a narrow strip of its skin that is a worn edge from
    side to side: between that ring and the next, for these points, 0 at the edge and 1 away from it. None: a strip that has no edge."""
    mesh = bmesh.new()
    # An end with small round corners takes no frame: it would cross itself there.
    ring, near = mesh.faces.layers.int.new("fr_ring"), mesh.verts.layers.float.new("fr_near")
    rows = [[mesh.verts.new(p) for p in line] for line in rings]
    for a, b in zip(rows, rows[1:]):
        for i in range(len(a)): mesh.faces.new((a[i], a[(i + 1) % len(a)], b[(i + 1) % len(a)], b[i]))
    mesh.faces.ensure_lookup_table()
    for k, points, p, q in rims:
        for i in points:
            j = (i + 1) % len(rows[k])
            mesh.faces[k * len(rows[k]) + i][ring] = 2 if p is None else 1
            for row, at in ((rows[k], p), (rows[k + 1], q)) if p is not None else (): row[i][near] = row[j][near] = at
    for face in (mesh.faces.new(rows[0][::-1]), mesh.faces.new(rows[-1])): face[ring] = 2 if len(rows[0]) > 4 else 0
    bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces)
    return tell(kit._new_object(name, mesh, slot, "metres", "xz"), lods, kind, number, wear)


def under(kit, name, slot, z, size, at, lods):
    """The underside of a cap: looked at from below, a block that stands on a plane is open."""
    Body().fill(rounded(size[0], size[1], .0010, 1, at), [], lambda u, v, w=0.: Vector((u, v, z - w))).made(kit, name, slot, lods, wear=False)


def settle(kit, stands=True):
    """The last step of a model: what is only drawn from across a room needs no worn edges, and what stands on the floor says so."""
    for part in kit.parts:
        if str(part.get("fr_lods")) == "2": part["fr_wear"] = False
        if stands: part["fr_stands"] = True


def along(section, *stations):
    """Rings of a (y, z) section at stations x, or at (x, scale, middle z)."""
    out = []
    for at in stations:
        x, k, mid = at if isinstance(at, tuple) else (at, 1., 0.)
        out.append([(x, y * k, mid + (z - mid) * k) for y, z in section])
    return out


def upright(section, *stations):
    return [[(x, y, z) for x, y in section] for z in stations]


def cap_section(lv, top):
    """A snapped-on cap: lips that turn in below, straight sides, round shoulders, a top with the least crown."""
    half, r, high, steps = DEEP + .0015, .0120, CAP - .0008, (5, 3, 1)[lv]
    line = [(half - .0030, -LAP + .0012), (half - .0010, -LAP), (half, -LAP + .0010)] if lv == 0 else [(half, -LAP)]
    line += [(half - r + r * math.cos(a), high - r + r * math.sin(a)) for a in (math.pi / 2. * k / steps for k in range(steps + 1))]
    return [(y, top + z) for y, z in line + [(0., CAP)] * (lv == 0) + [(-y, z) for y, z in line[::-1]]]


def stile_section(hw, sx, lv):
    """One bent sheet: round outside corners, an edge that goes down beside the strip with the slots, and in its end a cover strip between two lines."""
    r, steps = .0070, (3, 2, 1)[lv]
    ox, ix = hw - .0005, hw - STILE
    line = [(ox - r + r * math.sin(math.pi / 2. * k / steps), -DEEP + r - r * math.cos(math.pi / 2. * k / steps)) for k in range(steps + 1)]
    line = ([(ix, -.0210), (ix, -DEEP + .0012), (ix + .0012, -DEEP)] if lv == 0 else [(ix, -DEEP)]) + line
    if lv == 0: line += [(ox, -.0182), (ox - .0016, -.0178), (ox - .0016, -.0170), (ox, -.0166)]
    line += [(x, -y) for x, y in line[::-1]]
    return [(sx * x, y) for x, y in line]


def bow(seed, hw, z0, z1):
    """Cloth over a soft board: it swells here and sinks there, a millimetre in all."""
    rnd = random.Random(seed)
    waves = [(rnd.uniform(1.5, 4.5) / hw, rnd.uniform(2., 6.), rnd.uniform(0., 6.28), rnd.uniform(.15, .34)) for _ in range(4)]

    def at(u, v):
        edge = min(1., (hw - abs(u)) / .05) * min(1., (v - z0) / .05) * min(1., (z1 - v) / .05)
        return .001 * max(0., edge) * (.25 + sum(a * math.sin(f * u + g * v + p) for f, g, p, a in waves))
    return at


def cloth(kit, lv, lods, plane, hw, z0, z1, swell, number):
    """A board wrapped in cloth: the cloth rolls over its edge and goes down into the gap."""
    nu, nv = (max(2, round(hw / .11)), 7) if lv == 0 else (1, 1)
    r, edge, corner = .006, .0045, (3, 1, 1)[lv]
    face = .0280

    def line(d):
        # Against the clock; points along the sides, where the grid inside has its own.
        w, top, low, k = hw - d, z1 - d, z0 + d, max(r - d, 0.)
        us = [w * (2. * i / nu - 1.) for i in range(1, nu)]
        vs = [low + (top - low) * i / nv for i in range(1, nv)]
        out = []
        for quarter, (sx, v, side) in enumerate(((1, low, [(w, q) for q in vs]), (1, top, [(-u, top) for u in us]), (-1, top, [(-w, q) for q in vs[::-1]]), (-1, low, [(u, low) for u in us]))):
            for j in range(corner + 1):
                a = math.radians(-90. + 90. * quarter + 90. * j / corner)
                out.append((sx * (w - k) + k * math.cos(a), v + (k if v == low else -k) + k * math.sin(a)))
            out += side
        return out

    body, steps = Body(), (3, 1, 1)[lv]
    rings = [[plane(u, v, face - edge * (1. - math.cos(a))) for u, v in line(edge * (1. - math.sin(a)))] for a in (math.pi / 2. * k / steps for k in range(steps + 1))]
    body.rings(rings + [[plane(u, v, .0215) for u, v in line(0.)]])
    if lv:
        body.fill(line(edge), [], plane, face)
    else:
        ring, near = body.mesh.faces.layers.int.new("fr_ring"), body.mesh.verts.layers.float.new("fr_near")
        outer, inner = ([body.mesh.verts.new(plane(u, v, face + (swell(u, v) if d > edge else 0.))) for u, v in line(d)] for d in (edge, edge + .007))      # its rim is the roll's
        for v in inner: v[near] = 1.
        for i in range(len(outer)):
            j = (i + 1) % len(outer)
            quad = (outer[i], outer[j], inner[j], inner[i]) if (inner[i].co - inner[j].co).length > 3e-5 else (outer[i], outer[j], inner[j])
            body.mesh.faces.new(quad)[ring] = 1
        d = edge + .007
        grid = [[body.mesh.verts.new(plane(u, v, face + swell(u, v))) for u in ((hw - d) * (2. * i / nu - 1.) for i in range(nu + 1))] for v in (z0 + d + (z1 - z0 - 2. * d) * j / nv for j in range(nv + 1))]
        for a, b in zip(grid, grid[1:]):
            for i in range(nu): body.mesh.faces.new((a[i], a[i + 1], b[i + 1], b[i]))[ring] = 2
    body.made(kit, "fabric", worn("Prop_FabricCubicle"), lods, number=number)


def strips(kit, lv, lods, hw, z0, z1):
    """The strips that shelves and bins hang on, slots an inch apart, and the dark behind them."""
    steel, dark = worn("Prop_SteelPutty"), worn("Prop_PlasticBlack")
    count = int((z1 - z0 - .050) / PITCH)
    zs = [z0 + .026 + PITCH * k for k in range(count + 1)]
    mid = hw - STILE - STRIP / 2.
    for plane in (s.front(0.), s.back(0.)):
        for sx in (-1, 1):
            x = sx * mid
            if lv == 0:
                # Cut by hand, the fewest faces that leave the slots open: a column each side, a bridge between two slots.
                a, b, c, d = x - STRIP / 2., x - SLOT[0] / 2., x + SLOT[0] / 2., x + STRIP / 2.
                body = Body()
                quad = lambda u0, v0, u1, v1, w0=.0263, w1=None: body.mesh.faces.new([body.mesh.verts.new(plane(u, v, w)) for u, v, w in ((u0, v0, w0), (u1, v0, w1 or w0), (u1, v1, w1 or w0), (u0, v1, w0))])
                quad(a, z0, b, z1), quad(c, z0, d, z1)
                lows = [z0] + [z + SLOT[1] / 2. for z in zs]
                for low, high in zip(lows, [z - SLOT[1] / 2. for z in zs] + [z1]): quad(b, low, c, high)
                for z in zs:
                    # The sheet's own thickness shows on the two long sides.
                    quad(b, z - SLOT[1] / 2., b + .0004, z + SLOT[1] / 2., .0263, .0240), quad(c - .0004, z - SLOT[1] / 2., c, z + SLOT[1] / 2., .0240, .0263)
                body.made(kit, "slotted strip", steel, lods, wear=False)
            else:
                if lv == 1:
                    body = Body()
                    for z in zs: body.mesh.faces.new([body.mesh.verts.new(plane(x + u, z + v, .0271)) for u, v in ((-.0021, -.007), (.0021, -.007), (.0021, .007), (-.0021, .007))])
                    body.made(kit, "slot", dark, lods, wear=False)


def glide(kit, lv, lods, x, y, height, radius, slot):
    """A foot on a thread: a disc, the thread, the nut that locks it."""
    if lv > 1: return
    ring = lambda r, z, sides: [(x + u, y + v, z) for u, v in s.circle(r, sides)]
    if lv == 0:
        bar(kit, "glide", slot, [ring(radius * .9, 0., 12), ring(radius, .0015, 12), ring(radius, .0050, 12), ring(radius * .45, .0078, 12)], lods, wear=False)
        bar(kit, "glide thread", slot, [ring(.0042, .0070, 8), ring(.0042, height + .004, 8)], lods, wear=False)
        if height > .016: bar(kit, "glide nut", slot, [ring(.0085, height - .0075, 6), ring(.0085, height - .0010, 6)], lods, wear=False)
    else: bar(kit, "glide", slot, [ring(radius, 0., 6), ring(radius * .6, height + .002, 6)], lods, wear=False)


def covers(kit, lv, lods, inner, form, outlets, number):
    """The wires run behind a cover that snaps on. It has a fold along its upper edge and a place to break out for each outlet."""
    dark = worn("Prop_PlasticBlack")
    core = .0235 if lv < 2 else .0300
    bar(kit, "wireway", dark, along([(core, BASE + .002), (core, COVER - .002), (-core, COVER - .002), (-core, BASE + .002)], -inner, inner), lods, wear=False)
    if lv == 2: return
    line = [(.0250, .0008), (.0290, 0.), (.0302, .0012), (.0302, .0790), (.0291, .0806), (.0291, .0826), (.0302, .0842), (.0302, .0965), (.0290, .0988), (.0250, .1000)]
    if lv: line = [(.0250, 0.), (.0302, .0010), (.0302, .0980), (.0250, .1000)]
    for side, turn in (("front", -1.), ("back", 1.)):
        half = inner - .0012
        # Kicked once, a cover hangs open at one end.
        sprung = {"B": ("front", 1. if max(outlets("front")) > 0. else -1., .0036), "D": ("back", -1., .0042)}.get(form)
        open_ = lambda x: 0. if not sprung or sprung[0] != side else sprung[2] * max(0., (sprung[1] * x / half + .25) / 1.25) ** 2
        xs = [-half, half] if not sprung or sprung[0] != side else [-half, -.25 * half, .1 * half, .45 * half, .75 * half, half][::1]
        section = [(y, BASE + z) for y, z in line] + [(.0240, COVER), (.0240, BASE)]
        bar(kit, "raceway cover", dark, [[(x, turn * (y + open_(x)), z) for y, z in section] for x in xs], lods)
        plane = s.front(0.) if turn < 0. else s.back(0.)
        for u in outlets(side):
            lost = form == "C" and side == "front" and u == outlets(side)[0]
            if lv and not lost: continue
            # The line along which it breaks out is a groove; where it is gone one looks at the metal behind.
            face = .0302 + open_(-turn * u)
            if lost:
                Body().fill(rounded(.0690, .0400, .0014, 1, (u, .0700)), [], plane, face + .0002).made(kit, "knockout gone", worn("Prop_SteelPutty"), lods, wear=False)
                if lv == 0: Body().rings([[plane(p, q, face + w) for p, q in rounded(.0690 + d, .0400 + d, .0014 + d / 2., 1, (u, .0700))] for d, w in ((0., .0002), (0., .0009), (.0026, .0009), (.0032, 0.))]).made(kit, "knockout edge", dark, lods, wear=False)
            else: block(kit, "knockout", dark, plane, (.0712, .0422, .0007), .0014, .0005, 1, lods, (u, .0700), face, number=number)


def receptacles(kit, lv, lods):
    """Unity's own duplex outlets in a collar, where its panel has them."""
    import outlet_box_common as B
    import outlet_panel_powered as unity
    for name, frame, plane, u in (("receptacle_front", B.front_frame(unity.UNIT_X * B.MM, -unity.RAIL_FACE * B.MM, unity.RAIL_Z * B.MM), s.front(0.), .300),
                                  ("receptacle_back", B.back_frame(-unity.UNIT_X * B.MM, unity.RAIL_FACE * B.MM, unity.RAIL_Z * B.MM), s.back(0.), .300)):
        if lv == 0:
            part = tell(unity.receptacle(kit, frame, name), lods, wear=False)
            for k, material in enumerate(part.data.materials):
                if material.name == "Prop_PlasticBlack": part.data.materials[k] = kit._material(worn("Prop_PlasticBlack"))
        else: Body().fill(rounded(.070, .036, .002, 1, (u, .070)), [], plane, .0312).made(kit, name, "Prop_NylonIvory", lods, wear=False)


def pinned(kit, lods, lv, form, name, hw, high, swell, levels_of_paper):
    """What people pinned up: letters under one pin, notes, a card. The cloth's own swell carries them."""
    white, black, count = worn("Prop_PlasticWhite"), worn("Prop_PlasticBlack"), [0]
    planes = {"ahead": s.front(0.), "behind": s.back(0.)}

    def over(side, u0, v0):
        base, lift = planes[side], (swell[side] if lv == 0 else lambda u, v: 0.)
        return lambda u, v, w=0.: base(u, v, .0280 + lift(u, v) + w)

    def sheet(side, kind, at, size, turn, curl):
        count[0] += 1
        paper(kit, "note" if kind == NOTE else "memo", over(side, *at), at, size, turn, white, lods, levels_of_paper, kind, own(name + form, count[0]), curl if lv == 0 else 0., .0010, .6 if kind == NOTE else 1.)

    def letter(side, x, z, turn, curl):
        sheet(side, PAGE, (x, z), LETTER, turn, curl)
        if lv: return
        c, t = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        u, v = .07 * LETTER[0], LETTER[1] / 2. - .012
        at, plane = (x + u * c - v * t, z + u * t + v * c), over(side, x, z)
        rings = [[plane(p, q, w) for p, q in s.circle(r, 10, at)] for r, w in ((.0040, .0088), (.0050, .0080), (.0046, .0066), (.0024, .0052), (.0024, .0030), (.0042, .0018), (.0044, .0008))]
        Body().rings(rings).fill(s.circle(.0040, 10, at), [], plane, .0088).made(kit, "pin", black, lods, wear=False)

    z = high - .30
    if form == "B":
        letter("ahead", -hw * .46, z, 1.4, .018)
        letter("ahead", hw * .34, z + .035, -2.2, .020)
        sheet("ahead", NOTE, (hw * .36, z - .175), (.0762, .0762), -5., .012)
        letter("behind", hw * .30, z - .020, 1.9, .018)
    if form == "C":
        letter("behind", -hw * .32, z + .020, -1.6, .020)
        sheet("behind", NOTE, (hw * .30, z + .060), (.0762, .0762), 3., .013)
        sheet("behind", NOTE, (hw * .58, z + .020), (.0762, .0762), -4., .009)
        letter("ahead", hw * .22, z - .010, 2.6, .019)


def foot(kit, lv, lods, x):
    """A bent steel channel across the screen's end, closed by plugs at the toes, and the bracket that clamps the frame."""
    steel, dark = worn("Prop_SteelPutty"), worn("Prop_PlasticBlack")
    stations = ((-.2350, .0185), (-.2325, .0210), (-.2150, .0250), (-.0720, .0415), (-.0600, .0420), (.0600, .0420), (.0720, .0415), (.2150, .0250), (.2325, .0210), (.2350, .0185))
    if lv: stations = stations[::9] if lv == 2 else (stations[0], stations[2], stations[3], stations[6], stations[7], stations[9])
    if lv == 2: stations = ((-.2350, .0200), (-.0700, .0420), (.0700, .0420), (.2350, .0200))
    steps, rings = (3, 1, 1)[lv], []
    for y, h in stations:
        r, hw = .0045, .0255 - (.0015 if abs(y) > .2340 else 0.)
        line = [(hw, .006)] + [(hw - r + r * math.cos(a), .006 + h - r + r * math.sin(a)) for a in (math.pi / 2. * k / steps for k in range(steps + 1))]
        rings.append([(x + u, y, z) for u, z in line + [(-u, z) for u, z in line[::-1]]])
    bar(kit, "stabiliser foot", steel, rings, lods)
    if lv < 2:
        for y in (-.213, .213): bar(kit, "toe glide", dark, [[(x + u, y + v, z) for u, v in s.circle(.011, 12 if lv == 0 else 6)] for z in (0., .0070)], lods, wear=False)
    for plane in (s.front(0.), s.back(0.)):
        block(kit, "foot bracket", steel, plane, (.0290, .0850, .0050), .0040, .0012, min(lv, 1), lods, (x if plane(1., 0.).x > 0. else -x, .0905), DEEP)
        if lv == 0:
            for dz in (.072, .112):
                u = x if plane(1., 0.).x > 0. else -x
                Body().rings([[plane(p, q, DEEP + w) for p, q in s.circle(r, 12, (u, dz))] for r, w in ((.0034, .0070), (.0046, .0062), (.0048, .0050))]).fill(s.circle(.0034, 12, (u, dz)), [], plane, DEEP + .0070).made(kit, "bracket screw", steel, lods, TOUCHED, wear=False)
                Body().fill(rounded(.0009, .0056, .0003, 1, (u, dz)), [], plane, DEEP + .0071).made(kit, "screw slot", dark, lods, wear=False)


def panel(kit, name, width, height, form="A", levels=2, free=False, powered=False):
    use(kit)
    data = s.dress(kit, name)
    steel, dark = worn("Prop_SteelPutty"), worn("Prop_PlasticBlack")
    hw, top = width / 2., height - CAP
    inner, board = hw - STILE, hw - STILE - STRIP - GAP
    z0, z1 = COVER + .0030, top - .0160 - GAP
    swell = {side: bow(f"{name}{form}{side}", board, z0, z1) for side in ("ahead", "behind")}
    places = ([.300, -.300] if width > 1. else [.130])
    outlets = lambda side: [u for u in places if not (powered and u > 0.)]
    for lv in range(levels):
        lods = str(lv)
        # The cap, and the plug at each end.
        section, plug = cap_section(lv, top), (.0125, .0125, 0.)[lv]
        seam = .0006 if lv == 0 else 0.
        bar(kit, "top cap", steel, along(section, -hw + plug + seam, hw - plug - seam), lods)
        if lv < 2:
            end = hw + .0045 if free else hw - .0003
            small = [(y * .986, top + (z - top) * .986) for y, z in section]
            for sx in (-1, 1):
                rings = along(small, sx * (hw - plug), sx * (end - (.0040 if free else .0010)), *(((sx * (end - .0012), .965, top + .006), (sx * end, .90, top + .006)) if free else ((sx * end, .975, top + .006),)) if lv == 0 else (sx * end,))
                if lv == 0 and not free:
                    # Moulded: a rim round a sunk face.
                    rings += along(small, (sx * (end - .00002), .86, top + .006), (sx * (end - .0012), .83, top + .006))
                bar(kit, "cap end", steel, rings, lods, wear=lv == 0)
        elif free:
            for sx in (-1, 1): bar(kit, "cap end", steel, along(section, sx * hw, sx * (hw + .0045)), lods)
        # The frame: a stile at each side, a rail below the cap, and the strips between stile and cloth.
        for sx in (-1, 1): bar(kit, "end trim", steel, upright(stile_section(hw, sx, lv), BASE, top - LAP + .0012), lods)      # the cap laps over it
        if lv:
            for sx in (-1, 1): bar(kit, "strip", steel, upright([(sx * x, y) for x, y in ((inner - STRIP, -.0263), (inner + .001, -.0263), (inner + .001, .0263), (inner - STRIP, .0263))], COVER, top + .002), lods, wear=False)
        strips(kit, lv, lods, hw, COVER + .0005, top - .0005)
        rail = inner - STRIP - .0004
        bar(kit, "top rail", steel, along([(.0300, top + .001), (-.0300, top + .001), (-.0300, top - .0160), (.0300, top - .0160)], -rail, rail), lods)
        # What one sees in the gaps.
        bar(kit, "frame dark", dark, along([(.0222, COVER - .003), (.0222, top), (-.0222, top), (-.0222, COVER - .003)], -inner - .002, inner + .002), lods, wear=False)
        for side, plane in (("ahead", s.front(0.)), ("behind", s.back(0.))): cloth(kit, lv, lods, plane, board, z0, z1, swell[side], own(name + form + side, 1))
        covers(kit, lv, lods, inner, form, outlets, own(name, 7))
        if powered and lv < 2: receptacles(kit, lv, lods)
        if free:
            for sx in (-1, 1): foot(kit, lv, lods, sx * (hw - STILE / 2.))
        else:
            for sx in (-1, 1): glide(kit, lv, lods, sx * (hw - STILE / 2. - .003), 0., BASE, .0130, dark)
    s.fits(kit, data, .0042)
    # Paper hangs off a partition farther than the partition is thick, and nobody walks into it.
    for lv in range(levels): pinned(kit, str(lv), lv, form, name, board, z1, swell, (0, 2, 2)[lv])
    settle(kit)


def post(kit, name, height, levels=1):
    """A square tube. A strip is snapped into every side and leaves a line at each of its edges; the cap is a separate moulding."""
    use(kit)
    data = s.dress(kit, name)
    steel = worn("Prop_SteelPutty")
    half, r = .0320, .0080
    for lv in range(levels):
        lods, steps = str(lv), (3, 1, 1)[lv]
        quarter = [(half - r + r * math.sin(a), -half + r - r * math.cos(a)) for a in (math.pi / 2. * k / steps for k in range(steps + 1))]
        if lv == 0: quarter = [(-.0195, -half), (-.0190, -half + .0014), (-.0182, -half + .0014), (-.0177, -half), (.0177, -half), (.0182, -half + .0014), (.0190, -half + .0014), (.0195, -half)] + quarter
        line = [(x * c - y * t, x * t + y * c) for c, t in ((1, 0), (0, 1), (-1, 0), (0, -1)) for x, y in quarter]
        bar(kit, "post", steel, upright(line, .012, height - .0108), lods)
        ring = lambda inset, z: [(u, v, z) for u, v in rounded(2. * (half - inset), 2. * (half - inset), r - min(inset, .006), steps)]
        bar(kit, "post neck", worn("Prop_PlasticBlack") if levels < 1 else steel, [ring(.0022, height - .0120), ring(.0022, height - .0090)], lods, wear=False)
        bar(kit, "end cap", steel, [ring(.0006, height - .0098), ring(.0002, height - .0090), ring(.0002, height - .0032), ring(.0012, height - .0011), ring(.0036, height)] if lv == 0 else [ring(.0002, height - .0100), ring(.0002, height)], lods)
        if lv < 2:
            n = (8, 6)[lv]
            bar(kit, "glide", steel, [[(u, v, z) for u, v in s.circle(.0140, n)] for z in (0., .0050)], lods, wear=False)
            bar(kit, "glide thread", steel, [[(u, v, z) for u, v in s.circle(.0050, 6)] for z in (.0045, .0130)], lods, wear=False)
    settle(kit)
    s.fits(kit, data)


WIDE, NARROW = 1.524, .762
for _name, _build in {
        "CubiclePanelShort": lambda kit, form: panel(kit, "Kit_CubiclePanelShort", NARROW, 1.52, form),
        "CubiclePanel": lambda kit, form: panel(kit, "Kit_CubiclePanel", WIDE, 1.52, form),
        "CubiclePanelTall": lambda kit, form: panel(kit, "Kit_CubiclePanelTall", WIDE, 1.65, form),
        "CubiclePanel_Powered": lambda kit, form: panel(kit, "Kit_CubiclePanel_Powered", WIDE, 1.52, form, powered=True),
        "PanelPost": lambda kit, form: post(kit, "Kit_PanelPost", 1.52), "PanelPostTall": lambda kit, form: post(kit, "Kit_PanelPostTall", 1.65),
        "PanelFreestanding_1350": lambda kit, form: panel(kit, "Kit_PanelFreestanding_1350", WIDE, 53 * .0254, form, 3, True),
        "PanelFreestanding_1650": lambda kit, form: panel(kit, "Kit_PanelFreestanding_1650", WIDE, 1.65, form, 3, True),
        "PanelFreestanding_2160": lambda kit, form: panel(kit, "Kit_PanelFreestanding_2160", WIDE, 85 * .0254, form, 3, True),
        "CubiclePanel_1350": lambda kit, form: panel(kit, "Kit_CubiclePanel_1350", WIDE, 53 * .0254, form, 3), "CubiclePanel_2160": lambda kit, form: panel(kit, "Kit_CubiclePanel_2160", WIDE, 85 * .0254, form, 3),
        "CubiclePanelShort_1350": lambda kit, form: panel(kit, "Kit_CubiclePanelShort_1350", NARROW, 53 * .0254, form, 3), "CubiclePanelShort_2160": lambda kit, form: panel(kit, "Kit_CubiclePanelShort_2160", NARROW, 85 * .0254, form, 3),
        "PanelPost_1350": lambda kit, form: post(kit, "Kit_PanelPost_1350", 53 * .0254, 3), "PanelPost_2160": lambda kit, form: post(kit, "Kit_PanelPost_2160", 85 * .0254, 3)}.items():
    for _form in "ABCD": globals()[f"build_{_name}" + ("" if _form == "A" else "__" + _form)] = lambda kit, build=_build, form=_form: build(kit, form)
