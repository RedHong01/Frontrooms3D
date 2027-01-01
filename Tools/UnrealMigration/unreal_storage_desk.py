"""The desk of the office, for the Unreal build only: a steel frame desk of about 1985. A laminate top whose brown core shows as a line
along its edge, tube legs on glides that screw in, rails bolted between them, a modesty panel with hems and beads, a tray for the wires,
and a pedestal with two small drawers and a file drawer that have moulded cups for the fingers.

Unity's size, stand, sockets and collision stay (Tools/Blender/frontrooms_kit/assets/office_desk.py). Blender axes: -y is the side one sits
at, z up, the origin on the floor.
"""
import math

import unreal_shapes as s
from unreal_shapes import Body, hole, opening, rounded
from unreal_storage import along, bar, settle
from unreal_storage_files import Stuck, hang, holder, lock, register, sheet_side
from unreal_wear import TOUCHED, own, use, worn

MODELS = {"office_desk": ("Kit_OfficeDesk", "ABC")}
SMOOTH_ANGLE, REFINE = 30.0, False

W, D, TOP, THICK = 1.524, .762, .740, .030
LEG, UNDER = .040, TOP - THICK + .0005
LEG_X, LEG_Y = W / 2. - .030 - LEG / 2., D / 2. - .030 - LEG / 2.
GROMMET, HOLE = (-.470, .285), .0300
P_W, P_D, P_H = .380, .560, TOP - THICK                 # the pedestal stands inside the right legs, its front flush with theirs
P_X = LEG_X - LEG / 2. - .010 - P_W / 2.
P_FRONT = -LEG_Y - LEG / 2.


def worksurface(kit, lv, lods, form):
    """Chipboard between two sheets of laminate: the upper one lies over the edge strip, and its brown core shows as a thin line."""
    laminate, brown = worn("Prop_LaminateBeige"), worn("Prop_SteelBrown")
    n, r = (4, 2)[lv], .0090
    up = s.top(0.)
    ring = lambda inset, z: [up(u, v, z) for u, v in rounded(W - 2. * inset, D - 2. * inset, max(r - inset, .0005), n)]
    edge = ((.0012, TOP), (.0003, TOP - .0005), (0., TOP - .0012)) if lv == 0 else ((.0008, TOP), (0., TOP - .0010))
    top = Body().rings([ring(i, z) for i, z in edge])
    inside = (lambda d: s.circle(HOLE + d, (28, 12)[lv], GROMMET))
    top.fill(lambda d: rounded(W - 2. * (edge[0][0] + d), D - 2. * (edge[0][0] + d), max(r - edge[0][0] - d, .0005), n), [inside], up, TOP)
    top.made(kit, "worksurface", laminate, lods)
    Body().rings([ring(0., TOP - .0012), ring(.0002, TOP - .0015), ring(.0002, TOP - .0021), ring(0., TOP - .0024)]).made(kit, "laminate core", brown, lods, wear=False)
    band = [(0., TOP - .0024), (0., TOP - THICK + .0014), (.0014, TOP - THICK)] if lv == 0 else [(0., TOP - .0024), (0., TOP - THICK)]
    Body().rings([ring(i, z) for i, z in band]).made(kit, "edge band", laminate, lods)
    # The underside is raw backer sheet.
    plane = lambda u, v, w=0.: up(-u, v, -w)
    Body().fill(rounded(W - .003, D - .003, r, n), [], plane, -(TOP - THICK)).made(kit, "backer", brown, lods, wear=False)
    # The grommet: a collar with a lid that turns; the notch in the lid lets the cables through.
    gx, gy = GROMMET
    m = (28, 12)[lv]
    circle = lambda radius, z: [up(u, v, z) for u, v in s.circle(radius, m, GROMMET)]
    collar = [circle(.0262, TOP - .0210), circle(.0262, TOP + .0006), circle(.0268, TOP + .0012), circle(.0325, TOP + .0012), circle(.0338, TOP + .0006), circle(.0341, TOP)] if lv == 0 else [circle(.0262, TOP - .0210), circle(.0262, TOP + .0011), circle(.0340, TOP)]
    Body().rings(collar).made(kit, "grommet", brown, lods, TOUCHED, wear=False)
    Body().fill(s.circle(.0262, m, GROMMET), [], up, TOP - .0210).made(kit, "grommet well", brown, lods, wear=False)
    if form != "B":
        turn = {"A": 75., "C": 200.}[form]
        a0 = math.radians(turn)
        lid = [(gx + .0254 * math.cos(a), gy + .0254 * math.sin(a)) for a in (a0 + math.radians(38.) + math.radians(284.) * k / m for k in range(m + 1))]
        notch = [(gx + .0105 * math.cos(a0) + .0090 * math.cos(a), gy + .0105 * math.sin(a0) + .0090 * math.sin(a)) for a in (a0 - math.radians(105.) - math.radians(150.) * k / 6 for k in range(7))]
        line = lid + notch
        bar(kit, "grommet lid", brown, [[up(u, v, z) for u, v in line] for z in (TOP - .0026, TOP - .0004)], lods, wear=False)


def frame(kit, lv, lods, form):
    """Tubes and bent sheet. Every rail ends in a plate that is bolted to a leg."""
    brown, n = worn("Prop_SteelBrown"), (3, 1)[lv]
    tube = lambda w, h, r: rounded(w, h, r, n)
    for sx in (-1., 1.):
        for sy in (-1., 1.):
            x, y = sx * LEG_X, sy * LEG_Y
            bar(kit, "leg", brown, [[(x + u, y + v, z) for u, v in tube(LEG, LEG, .0045)] for z in (.0180, UNDER)], lods)
            # A plug closes the tube, and the glide screws into it.
            bar(kit, "leg plug", brown, [[(x + u * k, y + v * k, z) for u, v in tube(LEG, LEG, .0045)] for z, k in ((.0135, .90), (.0150, .97), (.0183, .97))], lods, wear=False)
            bar(kit, "glide", "Prop_Chrome", [[(x + u, y + v, z) for u, v in s.circle(r, (14, 6)[lv])] for z, r in ((0., .0150), (.0016, .0165), (.0050, .0165), (.0085, .0060), (.0140, .0050))[:: (1, 4)[lv]]], lods, wear=False)
        x, long = sx * LEG_X, LEG_Y - LEG / 2.
        for z, h, name in ((UNDER - .0250, .050, "end rail"), (.0750, .034, "foot rail")):
            bar(kit, name, brown, [[(x + u, y, z + v) for u, v in tube(.025, h, .0030)] for y in (-long, long)], lods)
        if lv == 0:
            for y in (-LEG_Y, LEG_Y):
                plane = s.right(x + LEG / 2., y, 0.) if sx > 0. else s.left(x - LEG / 2., y, 0.)
                for z in (UNDER - .0140, UNDER - .0360, .0750):
                    Body().rings([[plane(u, v, w) for u, v in s.circle(r, 12, (0., z))] for r, w in ((.0036, .0026), (.0048, .0020), (.0052, 0.))]).fill(s.circle(.0036, 12, (0., z)), [], plane, .0026).made(kit, "frame bolt", brown, lods, TOUCHED, wear=False)
    reach = LEG_X - LEG / 2.
    bar(kit, "back rail", brown, [[(x, LEG_Y + u, UNDER - .0250 + v) for u, v in tube(.025, .050, .0030)] for x in (-reach, reach)], lods)
    # In front of the knees an angle iron, or a shallow drawer for pencils.
    k0, k1 = -reach, P_X - P_W / 2. - .004
    angle = [(-LEG_Y - .0085, UNDER), (-LEG_Y - .0085, UNDER - .0440), (-LEG_Y - .0070, UNDER - .0450), (-LEG_Y - .0060, UNDER - .0440), (-LEG_Y - .0060, UNDER - .0025), (-LEG_Y + .0240, UNDER - .0025), (-LEG_Y + .0240, UNDER)]
    if form == "A": bar(kit, "front apron", brown, along(angle, k0, k1), lods)
    else: pencil_drawer(kit, lv, lods, (k0 + k1) / 2. - .02, form)
    hat = [(-.0240, 0.), (-.0240, -.0015), (-.0130, -.0015), (-.0110, -.0210), (.0110, -.0210), (.0130, -.0015), (.0240, -.0015), (.0240, 0.)]
    for x in ((-.200,) if form == "A" else (-.560, .175)): bar(kit, "cross brace", brown, [[(x + u, y, UNDER + v) for u, v in hat] for y in (-LEG_Y + .020, LEG_Y - .0125)], lods, wear=False)
    # Modesty panel: one sheet, hemmed above and below, two beads rolled along it.
    z0, z1, y = .330, UNDER - .048, LEG_Y + .002
    web = [(-.0005, z0 + .0030), (.0040, z0), (.0078, z0 + .0016), (.0080, z0 + .0160), (.0040, z0 + .0165)]
    for z in ((z0 + z1) / 2. - .070, (z0 + z1) / 2. + .070): web += [(.0040, z - .0090), (.0066, z - .0055), (.0074, z), (.0066, z + .0055), (.0040, z + .0090)] if lv == 0 else [(.0040, z - .0090), (.0074, z), (.0040, z + .0090)]
    web += [(.0040, z1 - .0165), (.0080, z1 - .0160), (.0080, z1)]
    bar(kit, "modesty panel", brown, along([(y + u, z) for u, z in web + [(u - .0016, z) for u, z in web[::-1] if u > .0035]], -reach + .0006, reach - .0006), lods)
    # A tray hangs under the back edge for the wires, and one cable goes down the leg to the floor.
    if lv == 0:
        tray = [(.0300, 0.), (.0300, -.0380), (.0285, -.0400), (-.0285, -.0400), (-.0300, -.0385), (-.0300, -.0160), (-.0288, -.0160), (-.0288, -.0380), (.0288, -.0388), (.0288, 0.)]
        bar(kit, "wire tray", brown, [[(x, .2950 + u, UNDER - .0005 + v) for u, v in tray] for x in (-.600, -.120)], lods, wear=False)
        gx, gy = GROMMET
        s.cable(kit, "cable", brown, s.curve([(gx + .006, gy, TOP - .0225), (gx + .004, gy + .004, TOP - .040), (gx - .030, gy + .010, UNDER - .030), (-.590, .300, UNDER - .034), (-.648, .318, UNDER - .050), (-LEG_X + .034, LEG_Y - .004, .560), (-LEG_X + .029, LEG_Y + .002, .300), (-LEG_X + .031, LEG_Y, .120), (-LEG_X + .038, LEG_Y + .004, .030), (-LEG_X + .064, LEG_Y + .016, .0036), (-LEG_X + .104, LEG_Y + .0500, .0036)], 3), .0034, 6, lods)
        for z in (.500, .230):
            band = [(-LEG_X + u, LEG_Y + v, z) for u, v in ((-.0216, -.0216), (.0205, -.0216), (.0370, -.0060), (.0370, .0060), (.0205, .0216), (-.0216, .0216))]
            s.cable(kit, "cable tie", brown, band + band[:1], .0016, 4, lods)


def pencil_drawer(kit, lv, lods, x, form):
    """A shallow moulded tray on two rails: a lip along its front to pull, open at the top."""
    brown, half, y0, y1, z0, z1 = worn("Prop_SteelBrown"), .245, -LEG_Y - .0120, -LEG_Y + .330, UNDER - .0480, UNDER - .0100
    out = .0060 if form == "C" else 0.
    front = [(0., z0 + .0040), (.0016, z0 + .0008), (.0050, z0), (.0160, z0 + .0020), (.0160, z0 + .0045), (.0060, z0 + .0040), (.0040, z0 + .0070), (.0040, z1 - .0080), (.0110, z1 - .0025), (.0110, z1), (.0010, z1), (0., z1 - .0010)]
    bar(kit, "pencil drawer front", brown, along([(y0 - out + u, z) for u, z in front], x - half, x + half), lods, TOUCHED)
    bar(kit, "pencil drawer", brown, along([(y0 + .010, z0 + .0060), (y0 + .010, z1 - .006), (y1, z1 - .006), (y1, z0 + .0060)], x - half + .006, x + half - .006), lods, wear=False)
    for sx in (-1., 1.): bar(kit, "pencil rail", brown, [[(x + sx * (half + u), y, v) for u, v in ((-.0040, z1 - .0160), (.0090, z1 - .0160), (.0090, UNDER), (.0240, UNDER), (.0240, UNDER - .0016), (.0108, UNDER - .0016), (.0108, z1 - .0178), (-.0040, z1 - .0178))] for y in (y0 + .012, y1)], lods, wear=False)


def drawer(kit, lv, lods, x, y, z0, z1, cup, key, card, number, form):
    """A pressed front with a moulded cup let into it."""
    putty, brown = worn("Prop_SteelPutty"), worn("Prop_SteelBrown")
    w, h = P_W - 2. * .0150 - 2. * .0030, z1 - z0
    zc, n = (z0 + z1) / 2., (3, 2)[lv]
    plane = s.front(y, x, zc)
    outline = lambda inset: rounded(w - 2. * inset, h - 2. * inset, max(.0026 - inset, .0004), (2, 1)[lv])
    body, at = Body(), (0., h / 2. - .0340 if h < .2 else h / 2. - .0360)
    body.rings(s.bevel(plane, outline, .0018, (2, 1)[lv]) + [[plane(u, v, -.0180) for u, v in outline(0.)]])
    well = hole(cup - .0070, .0250, .0055, n, at)
    if lv == 0:
        seat = opening(kit, "cup floor", body, plane, well, .0170, lv, .0006, None, lods)
        body.fill(lambda d: outline(.0018 + d), [seat], plane)
        # The cup: a flange on the sheet, a round lip, a floor that runs out to the front below the fingers.
        ring = lambda a, b, r, out, dz=0.: [plane(u, v + dz, out) for u, v in rounded(a, b, r, n, at)]
        Body().rings([ring(cup, .0320, .0080, 0.), ring(cup, .0320, .0080, .0008), ring(cup - .0012, .0308, .0074, .0016), ring(cup - .0060, .0260, .0056, .0016), ring(cup - .0080, .0240, .0050, .0004), ring(cup - .0110, .0200, .0060, -.0090), ring(cup - .0190, .0120, .0050, -.0150, .0020)][::-1], close=False).made(kit, "pull cup", brown, lods, TOUCHED, wear=False)
        Body().fill(rounded(cup - .0190, .0120, .0050, n, (at[0], at[1] + .0020)), [], plane, -.0150).made(kit, "cup floor", brown, lods, wear=False)
    else:
        body.fill(lambda d: outline(.0018 + d), [], plane)
        Body().fill(rounded(cup, .0320, .0080, n, at), [], plane, .0010).made(kit, "pull cup", brown, lods, TOUCHED, wear=False)
    body.made(kit, "drawer front", putty, lods, number=number)
    if key: lock(kit, lods, lv, plane, (w / 2. - .0340, at[1]), .0092, .0050)
    if card: holder(kit, lods, lv, putty, plane, (0., at[1] - .0560), (.0820, .0340), (.0710, .0250), .0006, -.7, number=number)


def pedestal(kit, lv, lods, form):
    putty, brown = worn("Prop_SteelPutty"), worn("Prop_SteelBrown")
    hw, back, low = P_W / 2., P_FRONT + P_D, .0180
    for sx in (-1., 1.): bar(kit, "pedestal side", putty, [[(P_X + u, v, z) for u, v in sheet_side(sx, hw, P_FRONT, back, lv, .0150, .0025)] for z in (low, P_H)], lods)
    rail = lambda z0, z1, name: bar(kit, name, putty, along([(P_FRONT + .0004, z0), (P_FRONT + .0004, z1), (P_FRONT + .0140, z1), (P_FRONT + .0140, z0)], P_X - hw + .0150, P_X + hw - .0150), lods)
    rail(P_H - .0150, P_H - .0006, "pedestal top rail")
    rail(low, low + .0150, "pedestal bottom rail")
    bar(kit, "pedestal back", putty, along([(back - .0010, low), (back - .0010, P_H), (back - .0040, P_H), (back - .0040, low)], P_X - hw + .0145, P_X + hw - .0145), lods, wear=False)
    bar(kit, "drawer void", brown, along([(P_FRONT + .0205, low + .004), (P_FRONT + .0205, P_H - .002), (back - .006, P_H - .002), (back - .006, low + .004)], P_X - hw + .0060, P_X + hw - .0060), lods, wear=False)
    for sx in (-1., 1.):
        for y in (P_FRONT + .030, back - .030): bar(kit, "pedestal glide", brown, [[(P_X + sx * (hw - .028) + u, y + v, z) for u, v in s.circle(r, (10, 6)[lv])] for z, r in ((0., .0125), (.0060, .0125), (.0100, .0050), (low + .001, .0050))[:: (1, 3)[lv]]], lods, wear=False)
    z, rows = low + .0150 + .0030, []
    for h, name in ((.3500, "file"), (.1500, "box"), (.1500, "box")):
        before = len(kit.parts)
        drawer(kit, lv, lods, P_X, P_FRONT - .0016, z, z + h, .1280, len(rows) == 2, not rows, own("desk " + form + name, len(rows)), form)
        rows.append(kit.parts[before:])
        z += h + .0030
    return rows


def desk(kit, form="A"):
    register()
    use(kit)
    data = s.dress(kit, "Kit_OfficeDesk")
    rows = [[], [], []]
    for lv in (0, 1):
        lods = str(lv)
        worksurface(kit, lv, lods, form)
        frame(kit, lv, lods, form)
        for row, parts in zip(rows, pedestal(kit, lv, lods, form)): row += parts
    s.fits(kit, data, .0042)
    stuck, front = Stuck(kit, [("0", 0), ("1", 2)], "desk " + form), s.front(P_FRONT - .0016)
    if form == "A": hang(rows[2], .0016, .06)
    if form == "B":
        stuck.tape(front, P_X - .060, .4560, 1.2)
        hang(rows[2], .0036, -.22)
    if form == "C":
        stuck.note(front, P_X + .090, .2050, 3.5, .011)
        stuck.tag(s.front(P_FRONT), P_X - .110, P_H - .0078, 0.)
        hang(rows[1], .0030, .14)
    settle(kit)


def build_OfficeDesk(kit): desk(kit, "A")
def build_OfficeDesk__B(kit): desk(kit, "B")
def build_OfficeDesk__C(kit): desk(kit, "C")
