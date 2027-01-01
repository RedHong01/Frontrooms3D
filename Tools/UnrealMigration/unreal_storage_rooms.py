"""Training rooms and store rooms, for the Unreal build only: tables on T-legs with a vinyl edge, the white board and the chalk board with
their trays, the easel with its pad, and steel shelves on angle posts, as a contract dealer sold them about 1988.

Unity's sizes, stands and collision stay (Tools/Blender/frontrooms_kit/assets/{_struct_l0,_struct_shared}.py). Blender axes: -y is the side
one sits at or looks at, z up, the origin on the floor (for the boards on the wall, at the floor below).
"""
import math
import random

from mathutils import Matrix, Vector

import kitlib
import unreal_shapes as s
from unreal_computers import paper
from unreal_shapes import Body, block, rounded, tell
from unreal_storage import along, bar, settle
from unreal_storage_files import CARD, Stuck, register
from unreal_storage_prints import seat
from unreal_storage_small import binder, sides
from unreal_wear import EDGES, PAGE, TOUCHED, own, use, worn

MODELS = {"structures_training_table": ("Kit_TrainingTable", "A"), "structures_training_table_row2": ("Kit_TrainingTable_Row2", "A"),
          "structures_training_table_row2_modesty": ("Kit_TrainingTable_Row2_Modesty", "A"), "structures_training_table_row2_tucked": ("Kit_TrainingTable_Row2_Tucked", "A"),
          "structures_training_table_row2_handouts": ("Kit_TrainingTable_Row2_Handouts", "A"),
          "structures_marker_board": ("Kit_MarkerBoard", "A"), "structures_marker_board_written": ("Kit_MarkerBoard_Written", "A"), "structures_marker_board_chalk": ("Kit_MarkerBoard_Chalk", "A"),
          "structures_flip_chart_easel": ("Kit_FlipChartEasel", "A"), "structures_flip_chart_easel_written": ("Kit_FlipChartEasel_Written", "A"), "structures_flip_chart_easel_pages_over": ("Kit_FlipChartEasel_PagesOver", "A"),
          "structures_steel_shelving": ("Kit_SteelShelving", "AB")}
SMOOTH_ANGLE, REFINE = 32.0, False
_DOVE, _BEIGE = {"Prop_LaminateFawn": "Prop_LaminateDove"}, {"Prop_SteelPutty_Worn": "Prop_SteelBeige_Worn"}
VARIANTS = {"Kit_TrainingTable": {"Kit_TrainingTable_Dove": _DOVE}, "Kit_TrainingTable_Row2": {"Kit_TrainingTable_Row2_Dove": _DOVE}, "Kit_TrainingTable_Row2_Modesty": {"Kit_TrainingTable_Row2_Modesty_Dove": _DOVE},
            "Kit_TrainingTable_Row2_Tucked": {"Kit_TrainingTable_Row2_Tucked_Charcoal": {"Prop_FabricNavy_Worn": "Prop_FabricCharcoal_Worn"}, "Kit_TrainingTable_Row2_Tucked_Teal": {"Prop_FabricNavy_Worn": "Prop_FabricTeal_Worn"}},
            "Kit_SteelShelving": {"Kit_SteelShelving_Beige": _BEIGE}, "Kit_SteelShelving__B": {"Kit_SteelShelving_Beige__B": _BEIGE}}


def start(kit, name):
    register()
    for slot, colour, rough in (("Prop_LaminateFawn", (.46, .38, .28), .5), ("Prop_LaminateDove", (.48, .47, .44), .5), ("Prop_Backer", (.20, .13, .07), .8), ("Prop_Hardboard", (.16, .085, .045), .6), ("Prop_Rubber", (.02, .02, .02), .8),
                                ("Prop_PlasticBlue", (.03, .06, .25), .4), ("Prop_PlasticRed", (.35, .03, .02), .4), ("Plenum_Dark", (.01, .01, .01), .9)): kitlib.register_slot(slot, colour, rough)
    for slot in ("Prop_SteelBeige", "Prop_FabricNavy", "Prop_FabricCharcoal", "Prop_FabricTeal"): worn(slot)
    use(kit)
    return s.dress(kit, name)


def tube(kit, name, slot, points, radius, n, lods, kind=None): return s.cable(kit, name, slot, points, radius, n, lods, kind)


def head(kit, name, slot, plane, at, radius, high, lods, sides_=6):
    """The head of a bolt."""
    ring = lambda r, out: [plane(u, v, out) for u, v in s.circle(r, sides_, at)]
    Body().rings([ring(radius * .84, high), ring(radius, high * .72), ring(radius, 0.)]).fill(s.circle(radius * .84, sides_, at), [], plane, high).made(kit, name, slot, lods, wear=False)


# ---------------------------------------------------------------- training tables
L, D, H, T, LEG = 1.524, .457, .737, .0286, 1.524 / 2. - .110


def table(kit, lv, lods, x0=0., modesty=False):
    """Laminate on chipboard, a soft vinyl edge hammered into a groove, two T-legs welded from tube, a stretcher bolted under their heads."""
    fawn, edge, steel, black = "Prop_LaminateFawn", worn("Prop_PVCEdge"), worn("Prop_SteelBlack"), worn("Prop_PlasticBlack")
    n, up, under = (5, 2, 1)[lv], s.top(0., x0, 0.), H - T
    line = lambda inset: rounded(L + .003 - 2. * inset, D + .003 - 2. * inset, .0265 - inset, n)
    ring = lambda inset, z: [up(u, v, z) for u, v in line(inset)]
    mould = ((.0036, H - .0003), (.0028, H + .0003), (.0012, H - .0002), (.0002, H - .0018), (0., H - .0040), (0., under + .0040), (.0002, under + .0018), (.0014, under + .0002), (.0031, under)) if lv == 0 else ((.0030, H), (0., H - .0030), (0., under + .0030), (.0030, under))
    Body().rings([ring(i, z) for i, z in mould]).made(kit, "t-mould", edge, lods)
    Body().fill(line(.0031), [], up, H).made(kit, "table top", fawn, lods, wear=False)
    Body().fill(line(.0030), [], lambda u, v, w=0.: up(-u, v, -w), -under).made(kit, "backer", "Prop_Backer", lods, wear=False)
    for sx in (-1., 1.):
        x = x0 + sx * LEG
        profile = lambda w, d, r: rounded(w, d, r, (2, 1, 1)[lv])
        bar(kit, "leg post", steel, [[(x + u, v, z) for u, v in profile(.0254, .0508, .0030)] for z in (.036, under - .0240)], lods)
        # The foot: a flat tube pressed thinner towards its ends, a cap in each, a glide below.
        rings = []
        for y, h in ((-.2050, .0230), (-.1850, .0250), (-.0420, .0320), (.0420, .0320), (.1850, .0250), (.2050, .0230)) if lv < 2 else ((-.2080, .0250), (.2080, .0250)):
            rings.append([(x + u, y, .0080 + h / 2. + v) for u, v in profile(.0254, h, .0036)])
        bar(kit, "foot runner", steel, rings, lods)
        bar(kit, "top rail", steel, [[(x + u, y, v) for u, v in ((-.0127, under), (.0127, under), (.0127, under - .0250), (-.0127, under - .0250))] for y in (-.190, .190)], lods, wear=lv == 0)
        if lv == 2: continue
        for sy in (-1., 1.):
            cap = [[(x + u * k, sy * y, .0195 + v * k) for u, v in profile(.0268, .0250, .0050)] for y, k in ((.2040, 1.), (.2105, 1.), (.2120, .84))]
            bar(kit, "foot cap", black, cap, lods, wear=False)
            bar(kit, "glide", black, [[(x + u, sy * .180 + v, z) for u, v in s.circle(.0115, (10, 6)[lv])] for z in (0., .0090)], lods, wear=False)
            if lv == 0:
                # A gusset in each corner where post and foot were welded, and the bead of the weld.
                bar(kit, "gusset", steel, [[(x + u, sy * v, z) for v, z in ((.0250, .0385), (.0560, .0385), (.0250, .0700))] for u in (-.0015, .0015)], lods, wear=False)
        if lv == 0:
            tube(kit, "weld", steel, [(x - .0120, -.0262, .0400), (x + .0120, -.0262, .0400)], .0022, 5, lods)
            for y in (-.160, .160): head(kit, "rail screw", steel, s.right(x + .0127, y, under - .0125) if sx > 0. else s.left(x - .0127, y, under - .0125), (0., 0.), .0052, .0030, lods, 8)
    shape = rounded(.0254, .0508, .0030, (2, 1, 1)[lv])
    bar(kit, "stretcher", steel, [[(x, .120 + u, under - .0506 + v) for u, v in shape] for x in (x0 - LEG + .0127, x0 + LEG - .0127)], lods)
    if lv == 0:
        for sx in (-1., 1.):
            x = x0 + sx * (LEG - .0127)
            bar(kit, "stretcher plate", steel, [[(x - sx * u, .120 + v, under - .0506 + w) for v, w in rounded(.0420, .0560, .0040, 2)] for u in (0., .0026)], lods, wear=False)
            for w in (-.0210, .0210): head(kit, "stretcher bolt", steel, s.left(x - .0026, .120 + .0165, 0.) if sx > 0. else s.right(x + .0026, .120 + .0165, 0.), (0., under - .0506 + w), .0050, .0034, lods)
    if modesty:
        y, z0, z1, w = D / 2. - .030, under - .320, under - .020, LEG - .020
        fold = [(y - .0006, z0 + .0010), (y, z0), (y + .0110, z0), (y + .0110, z0 + .0012), (y + .0012, z0 + .0012), (y + .0012, z1 - .0012), (y + .0110, z1 - .0012), (y + .0110, z1), (y, z1), (y - .0006, z1 - .0010)] if lv == 0 else [(y, z0), (y + .0100, z0), (y + .0016, z0 + .0016), (y + .0016, z1), (y, z1)]
        bar(kit, "modesty panel", steel, along(fold, x0 - w, x0 + w), lods)
        if lv < 2:
            for k in (-1., 0., 1.):
                x = x0 + k * (LEG - .120)
                angle = [(y - .0006, under), (y - .0250, under), (y - .0250, under - .0016), (y - .0022, under - .0016), (y - .0022, under - .0420), (y - .0006, under - .0420)]
                bar(kit, "panel bracket", steel, along(angle, x - .0150, x + .0150), lods, wear=False)
                if lv == 0:
                    for u in (-.0070, .0070): head(kit, "bracket screw", steel, s.front(y - .0022, x, under - .0320), (u, 0.), .0038, .0024, lods, 8)


def row(kit, lv, lods, modesty=False):
    steel = worn("Prop_SteelBlack")
    for sx in (-1., 1.): table(kit, lv, lods, sx * L / 2., modesty)
    if lv < 2:
        for y in (-.120, .120):
            block(kit, "ganging plate", steel, lambda u, v, w=0.: Vector((-u, y + v, H - T - w)), (.120, .046, .0026), .0060, .0006, 1, lods)
            if lv == 0:
                for u in (-.042, -.018, .018, .042): head(kit, "ganging screw", steel, lambda p, q, w=0., u=u: Vector((-p - u, y + q, H - T - .0026 - w)), (0., 0.), .0040, .0022, lods, 8)


def build_TrainingTable(kit):
    data = start(kit, "Kit_TrainingTable")
    for lv in (0, 1, 2): table(kit, lv, str(lv))
    s.fits(kit, data)
    settle(kit)


def rows(kit, name, modesty=False, more=None):
    data = start(kit, name)
    for lv in (0, 1, 2):
        row(kit, lv, str(lv), modesty)
        if more: more(kit, lv, str(lv))
    s.fits(kit, data, .0060)
    settle(kit)


def chairs(kit, lv, lods):
    """The stack chairs of the same room, each a level simpler than where it stands alone. In Unity they have their backs in the table top; here
    they are turned to the table."""
    from unreal_seats_stack import chair
    for k, x in enumerate((-1.14, -.38, .38, 1.14)):
        chair(kit, min(lv + 1, 2), lods, Matrix.Translation((x, -.428, 0.)) @ Matrix.Rotation(math.pi, 4, "Z"), seed=k)


def handouts(kit, lv, lods):
    """Four places laid for a course: stapled sheets, the course binder, a folded name card, a pencil; a paper cup by one of them."""
    import _struct_l0 as unity
    white, atlas = worn("Prop_PlasticWhite"), "Prop_PaperAtlas"
    for k, x in enumerate((1.14, .38, -.38, -1.14)):
        # On which side the binder lies; the card and the pencil keep clear of it. Farther away there are fewer sheets, and nothing may move for that.
        dice, lay_, side = random.Random(f"place {k}"), random.Random(f"beside {k}"), (-1., 0., 1., 1.)[k]
        y, turn, top = -.060, dice.uniform(-7., 7.), s.top(H)
        for j in range((3, 1, 1)[lv]):
            paper(kit, "handout", top, (x + dice.gauss(0., .0012) * j, y + dice.gauss(0., .0012) * j), (.216, .279), turn + .8 * j * dice.uniform(-1., 1.), white, lods, (0, 1, 2)[lv] if j == 2 or lv else 1, PAGE, own(f"handout {k}", j), .0045 if lv == 0 and j == 2 and k == 1 else 0., .0004 + .0003 * j)       # a binder lies on the others
        if lv == 0:
            c, t = math.cos(math.radians(turn)), math.sin(math.radians(turn))
            at = lambda u, v, w: Vector((x + u * c - v * t, y + u * t + v * c, H + .0014 + w))
            tube(kit, "staple", "Prop_Chrome", [at(-.096, .122, 0.), at(-.0945, .1225, .0005), at(-.086, .1255, .0005), at(-.0845, .126, 0.)], .0003, 4, lods)
        if side:
            thick, bx, by, lean = .040, x + side * (.218 if abs(x) > 1. else .240), y + .055, lay_.uniform(-6., 6.)
            if lv == 0:
                parts = binder(kit, thick, "Prop_Vinyl" if k == 0 else "Prop_FabricTeal", .62, (5 + k % 2, False), 2, 70 + k, lods)
                # On its side, the spine towards the reader.
                lay = Matrix.Translation((bx, by, H + .0014 + thick / 2.)) @ Matrix.Rotation(math.radians(lean), 4, "Z") @ Matrix.Rotation(math.radians(90.), 4, "Y") @ Matrix.Translation((0., 0., -.145))
                for part in parts: part.matrix_basis = lay @ part.matrix_basis
            else:
                c, t = math.cos(math.radians(lean)), math.sin(math.radians(lean))
                spot = lambda u, v: (bx + u * c - v * t, by + u * t + v * c)
                cloth = "Prop_Vinyl" if k == 0 else worn("Prop_FabricTeal")
                for z0, z1, w, d, slot in ((.0004, .0034, .29, .27, cloth), (.0034, thick - .0030, .276, .250, white), (thick - .0030, thick, .29, .27, cloth)):
                    bar(kit, "binder", slot, [[(*spot(u, v), H + z) for u, v in rounded(w, d, .003, 1)] for z in (z0, z1)], lods, wear=False)
                bar(kit, "binder", cloth, [[(*spot(u, v), H + z) for u, v in rounded(.29, .0030, .0010, 1, (0., -.1335))] for z in (.0004, thick)], lods, wear=False)
        if lv < 2:
            u0, v0, u1, v1 = seat(k)
            card = Body()
            layer = card.mesh.loops.layers.uv.new("UVMap")
            for way in (-1., 1.):
                quad = [(x - .050 * side + u * way * .100, .110 + v * way * .022, H + .0002 + (1. - v) * .0748) for u, v in ((1., 1.), (-1., 1.), (-1., 0.), (1., 0.))]
                for out in (1, -1):
                    face = card.mesh.faces.new([card.mesh.verts.new(Vector(p) + Vector((0., (0. if out > 0 else -way * .0005), 0.))) for p in quad][::out])
                    for loop, t_ in zip(face.loops, ((u0, v0), (u1, v0), (u1, v1), (u0, v1))[::out]): loop[layer].uv = t_ if out > 0 else (u0 + .0009, v0 + .0009)
            tell(kit._new_object("name card", card.mesh, atlas, "keep", "xz"), lods, wear=False)
        if lv == 0:
            pencil(kit, lods, Vector((x - .165 * (side or -1.), y - .02, H)), 74. + 32. * lay_.random(), unity)
    if lv < 2:
        n = (24, 10)[lv]
        ring = lambda r, z: [(-.62 + u, .09 + v, H + z) for u, v in s.circle(r, n)]
        cup = [ring(.0255, .0045), ring(.0352, .0890), ring(.0366, .0905), ring(.0378, .0922), ring(.0376, .0940), ring(.0362, .0940), ring(.0355, .0925), ring(.0275, .0030), ring(.0268, 0.)][::-1] if lv == 0 else [ring(.0268, 0.), ring(.0355, .0925), ring(.0376, .0930), ring(.0352, .0890), ring(.0255, .0045)]
        Body().rings(cup[::-1]).fill([(-.62 + u, .09 + v) for u, v in s.circle(.0255, n)], [], s.top(H), .0045).made(kit, "paper cup", white, lods, wear=False)


def pencil(kit, lods, at, turn, unity):
    """Six-sided, sharpened: the paint ends in six small bows, a ring of tin holds the rubber."""
    c, t = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    place = lambda d, r, a: at + Vector((c * d - t * r * math.cos(a), t * d + c * r * math.cos(a), .0037 + r * math.sin(a)))
    body = Body()
    layer = body.mesh.loops.layers.uv.new("UVMap")
    for d0, r0, d1, r1, ink in ((-.088, .0036, .066, .0036, "pencil_yellow"), (.066, .0036, .081, .0011, "manila"), (.081, .0011, .0865, .0003, "marker_black"), (-.100, .0036, -.088, .0038, "vcr_silver"), (-.106, .0034, -.100, .0035, "press_red")):
        u0, v0, u1, v1 = unity.colour(ink)
        for k in range(6):
            a, b = math.radians(60. * k + 30.), math.radians(60. * k + 90.)
            face = body.mesh.faces.new([body.mesh.verts.new(p) for p in (place(d0, r0, a), place(d0, r0, b), place(d1, r1, b), place(d1, r1, a))])
            for loop in face.loops: loop[layer].uv = ((u0 + u1) / 2., (v0 + v1) / 2.)
    tell(kit._new_object("pencil", body.mesh, "Prop_PaperAtlas", "keep", "xz"), lods, wear=False)


def build_TrainingTable_Row2(kit): rows(kit, "Kit_TrainingTable_Row2")
def build_TrainingTable_Row2_Modesty(kit): rows(kit, "Kit_TrainingTable_Row2_Modesty", True)
def build_TrainingTable_Row2_Tucked(kit): rows(kit, "Kit_TrainingTable_Row2_Tucked", False, chairs)
def build_TrainingTable_Row2_Handouts(kit): rows(kit, "Kit_TrainingTable_Row2_Handouts", False, handouts)


# ---------------------------------------------------------------- boards
def board(kit, name, face):
    """Enamelled steel on a core, held by extruded rails that meet in moulded corners; a tray along the whole width, with grooves for the pens."""
    import _struct_l0 as unity
    data = start(kit, name)
    metal, grey = "Trans_AluminiumSatin", worn("Prop_PlasticGrey")
    W_, H_, sill = 2.440, 1.220, .900
    front = s.front(0., 0., sill + .006 + H_ / 2.)
    u0, v0, u1, v1 = unity.rect({"clean": "BOARD_CLEAN", "written": "BOARD_WRITTEN", "chalk": "BOARD_CHALK"}[face], inset=1.)
    for lv in (0, 1, 2):
        lods = str(lv)
        bar(kit, "board core", "Prop_Hardboard", [[front(u, v, out) for u, v in rounded(W_ - .020, H_ - .020, .001, 1)] for out in (0., .0108)], lods, wear=False)
        w, h = W_ / 2. - .0195, H_ / 2. - .0195
        sheet = Body()
        layer = sheet.mesh.loops.layers.uv.new("UVMap")
        # Nothing this large hangs quite flat.
        nu, nv = ((8, 4), (2, 1), (1, 1))[lv]
        sag = lambda a, b: .0125 + (.0012 * math.sin(2.6 * a + .7) * math.sin(3.1 * b + .4) * (1. - a * a) * (1. - b * b) if lv == 0 else 0.)
        grid = [[(2. * i / nu - 1., 2. * j / nv - 1.) for i in range(nu + 1)] for j in range(nv + 1)]
        for lower, upper in zip(grid, grid[1:]):
            for i in range(nu):
                corners = (lower[i], lower[i + 1], upper[i + 1], upper[i])
                quad = sheet.mesh.faces.new([sheet.mesh.verts.new(front(a * w, b * h, sag(a, b))) for a, b in corners])
                for loop, (a, b) in zip(quad.loops, corners): loop[layer].uv = (u0 + (u1 - u0) * (a + 1.) / 2., v0 + (v1 - v0) * (b + 1.) / 2.)
        tell(kit._new_object("board face", sheet.mesh, "Prop_PaperAtlas", "keep", "xz"), lods, wear=False)
        # The rail's section, from the board outwards: a bead on the face, a flat with a groove, a round outer edge.
        line = [(.0215, .0130), (.0215, .0168), (.0200, .0185), (.0172, .0190), (.0160, .0210), (.0150, .0232), (.0120, .0240), (.0100, .0240), (.0092, .0230), (.0084, .0240), (.0038, .0240), (.0010, .0228), (0., .0200), (0., 0.), (.0215, 0.)] if lv == 0 else [(.0215, .0130), (.0205, .0188), (.0155, .0235), (.0030, .0240), (0., .0205), (0., 0.), (.0215, 0.)] if lv == 1 else [(.0215, .0130), (.0200, .0240), (0., .0240), (0., 0.), (.0215, 0.)]
        for turn in range(4):
            c, t = ((1, 0), (0, 1), (-1, 0), (0, -1))[turn]
            long, high = (W_, H_) if turn % 2 == 0 else (H_, W_)
            ring = lambda side: [front(x * c - y * t, x * t + y * c, out) for x, y, out in ((side * (long / 2. - d), -high / 2. + d, out) for d, out in line)]
            bar(kit, "frame", metal, [ring(-1.), ring(1.)], lods, wear=False)
        if lv < 2:
            for sx in (-1., 1.):
                for sz in (-1., 1.):
                    block(kit, "corner cap", grey, front, (.0385, .0385, .0284), .0075, (.0030, .0020)[lv], lv, lods, (sx * (W_ / 2. - .0160), sz * (H_ / 2. - .0160)))
        # The tray: up the wall, along with two grooves, and a lip that turns in.
        flat = lambda y, z: (-y, sill + z)
        tray = [flat(0., .0360), flat(.0016, .0360), flat(.0020, .0020), flat(.0060, .0004), flat(.0180, .0004), flat(.0200, -.0008), flat(.0270, -.0008), flat(.0290, .0004), flat(.0420, .0004), flat(.0440, -.0008), flat(.0510, -.0008), flat(.0530, .0004), flat(.0680, .0006), flat(.0722, .0034), flat(.0734, .0090), flat(.0728, .0160), flat(.0706, .0206), flat(.0716, .0220), flat(.0746, .0180), flat(.0750, .0090), flat(.0738, .0010), flat(.0690, -.0032), flat(0., -.0040)]
        if lv: tray = [flat(0., .0360), flat(.0030, .0360), flat(.0040, .0004), flat(.0680, .0004), flat(.0712, .0210), flat(.0750, .0180), flat(.0700, -.0036), flat(0., -.0040)]
        bar(kit, "tray", metal, along(tray, -W_ / 2. + .0060, W_ / 2. - .0060), lods, wear=False)
        for sx in (-1., 1.):
            plane = (s.right if sx > 0. else s.left)(sx * (W_ / 2. - .0070), 0., 0.)
            outline = lambda inset: [((u if sx > 0. else -u), v) for u, v in (rounded(.0780 - 2. * inset, .0420 - 2. * inset, .0080 - inset, (3, 1, 1)[lv], (-.0390, sill + .0160)) if sx > 0. else rounded(.0780 - 2. * inset, .0420 - 2. * inset, .0080 - inset, (3, 1, 1)[lv], (-.0390, sill + .0160))[::-1])]
            bar(kit, "tray end", grey, [[plane(u, v, w) for u, v in outline(i)] for i, w in ((0., 0.), (0., .0100), (.0020, .0118))], lods)
        if lv == 2: continue
        if face == "chalk": chalks(kit, lv, lods, sill, unity)
        else: pens(kit, lv, lods, sill)
        # The eraser: layers of felt glued into a moulded back.
        ex, ey, ez = -.75, -.0473, sill + .0006
        back = lambda inset: rounded(.1250 - 2. * inset, .0450 - 2. * inset, .0060 - inset, (3, 1)[lv], (ex, ey))
        top_ = s.top(ez)
        Body().rings([[top_(u, v, z) for u, v in back(i)] for i, z in (((.0040, .0340), (.0012, .0330), (0., .0300), (0., .0200), (.0020, .0180), (.0020, .0130)) if lv == 0 else ((.0030, .0340), (0., .0300), (0., .0130)))]).fill(back(.0040 if lv == 0 else .0030), [], top_, .0340).made(kit, "eraser back", grey, lods)
        f0, g0, f1, g1 = unity.colour("felt_grey")
        for k in range(7 if lv == 0 else 1):
            w = .0056 if lv == 0 else .0430
            y = ey - .0186 + .0062 * k if lv == 0 else ey
            felt = bar(kit, "eraser felt", "Prop_PaperAtlas", [[(ex + u, y + v, ez + z) for u, v in rounded(.1190, w, .0012, 1)] for z in (.0002, .0136)], lods, wear=False)
            paint(felt, (f0 + f1) / 2., (g0 + g1) / 2.)
    settle(kit, False)
    s.fits(kit, data, .0050)


def paint(part, u, v):
    """One colour of a picture for a whole part."""
    part["fr_uv"] = "keep"
    layer = part.data.uv_layers[0] if part.data.uv_layers else part.data.uv_layers.new(name="UVMap")
    for point in layer.data: point.uv = (u, v)


def pens(kit, lv, lods, sill):
    white, grey = worn("Prop_PlasticWhite"), worn("Prop_PlasticGrey")
    dice = random.Random("pens")
    for k, (x, ink) in enumerate(((.55, worn("Prop_PlasticBlack")), (.40, "Prop_PlasticBlue"), (-.30, "Prop_PlasticRed"), (-.46, grey))):
        a = math.radians(dice.uniform(-5., 5.) + (180. if k == 2 else 0.))
        y, n = -.0475, (12, 7)[lv]                          # the groove farther from the board: the other runs under its rail
        ring = lambda d, r: [Vector((x + d * math.cos(a) - r * math.cos(b) * math.sin(a), y + d * math.sin(a) + r * math.cos(b) * math.cos(a), sill + .0102 + r * math.sin(b))) for b in (2. * math.pi * j / n for j in range(n))]
        bar(kit, "marker", white if k != 3 else grey, [ring(d, r) for d, r in (((-.0600, .0070), (-.0590, .0084), (-.0560, .0090), (.0360, .0090), (.0370, .0078), (.0420, .0078)) if lv == 0 else ((-.0600, .0086), (.0400, .0086)))], lods, wear=False)
        bar(kit, "marker cap", ink, [ring(d, r) for d, r in (((.0376, .0092), (.0380, .0098), (.0470, .0098), (.0476, .0092), (.0484, .0098), (.0700, .0094), (.0712, .0084), (.0712, .0050)) if lv == 0 else ((.0376, .0096), (.0712, .0090)))], lods, wear=False)
        bar(kit, "marker end", ink, [ring(d, r) for d, r in ((-.0625, .0064), (-.0600, .0074))], lods, wear=False)


def chalks(kit, lv, lods, sill, unity):
    u0, v0, u1, v1 = unity.colour("chalk")
    for x, turn, long in ((.62, 4., .080), (.48, -8., .072), (-.35, 2., .034), (-.875, 12., .076), (-.28, 30., .016)):
        a, n = math.radians(turn), (10, 6)[lv]
        ring = lambda d, r: [Vector((x + d * math.cos(a) - r * math.cos(b) * math.sin(a), -.0350 + d * math.sin(a) + r * math.cos(b) * math.cos(a), sill + .0054 + r * math.sin(b))) for b in (2. * math.pi * j / n for j in range(n))]
        paint(bar(kit, "chalk", "Prop_PaperAtlas", [ring(d, r) for d, r in ((-long / 2., .0036), (-long / 2. + .0016, .0049), (long / 2. - .0060, .0050), (long / 2., .0030))], lods, wear=False), (u0 + u1) / 2., (v0 + v1) / 2.)
    dust = Body()
    layer = dust.mesh.loops.layers.uv.new("UVMap")
    for x0, x1, y0, y1 in ((-.95, -.42, .0320, .0410), (-.40, .30, .0300, .0410), (.34, .98, .0310, .0412)):
        face = dust.mesh.faces.new([dust.mesh.verts.new((x, -y, sill + .0007)) for x, y in ((x0, y1), (x1, y1 - .002), (x1 - .03, y0), (x0 + .05, y0 + .001))])
        for loop in face.loops: loop[layer].uv = ((u0 + u1) / 2., (v0 + v1) / 2.)
    tell(kit._new_object("chalk dust", dust.mesh, "Prop_PaperAtlas", "keep", "xz"), lods, wear=False)


def build_MarkerBoard(kit): board(kit, "Kit_MarkerBoard", "clean")
def build_MarkerBoard_Written(kit): board(kit, "Kit_MarkerBoard_Written", "written")
def build_MarkerBoard_Chalk(kit): board(kit, "Kit_MarkerBoard_Chalk", "chalk")


# ---------------------------------------------------------------- the easel
def easel(kit, name, written=False, over=0):
    """Three legs that slide out of one another and are held by a collar with a thumb screw, a spreader between them, a hardboard back with a
    tray, and a bar with two knobs that clamps the pad."""
    import _struct_l0 as unity
    data = start(kit, name)
    metal, satin, black = "Prop_Aluminium", "Trans_AluminiumSatin", worn("Prop_PlasticBlack")
    top = 1.850
    legs = [(Vector((sx * .330, -.009, .010)), Vector((sx * .300, .021, top))) for sx in (-1., 1.)] + [(Vector((0., .600, .010)), Vector((0., .035, top - .060)))]
    for lv in (0, 1, 2):
        lods, n = str(lv), (12, 8, 5)[lv]
        for k, (foot, head_) in enumerate(legs):
            at = lambda t: foot.lerp(head_, t)
            slide = .40 if k < 2 else .44
            tube(kit, "leg, upper", metal, [at(slide), at(1.)], .0110, n, lods)
            tube(kit, "leg, lower", metal, [at(.006), at(slide + .010)], .0084, n, lods)
            if lv == 2: continue
            way = (head_ - foot).normalized()
            tube(kit, "leg tip", "Prop_Rubber", [at(0.) - way * .0098, at(0.) + way * .0060, at(0.) + way * .0200], lambda t: .0124 if t < .6 else .0104, n, lods)
            p = at(slide)
            tube(kit, "collar", black, [p - way * .0120, p - way * .0100, p + way * .0130, p + way * .0150], lambda t: .0124 if t in (0., 1.) else .0140, n, lods)
            if lv == 0:
                out = Vector((1. if foot.x > 0. else -1., 0., 0.)) if k < 2 else Vector((1., 0., 0.))
                tube(kit, "thumb screw", black, [p + out * .0130, p + out * .0200], .0030, 6, lods)
                tube(kit, "thumb wheel", black, [p + out * .0200, p + out * .0206, p + out * .0254, p + out * .0260], lambda t: .0074 if t in (0., 1.) else .0084, 10, lods, TOUCHED)
        if lv < 2:
            block(kit, "top hinge", worn("Prop_SteelBlack"), s.top(top - .0850, 0., .022), (.0520, .0580, .0420), .0060, .0020, lv, lods)
            # What holds the board to the two front legs.
            for foot, head_ in legs[:2]:
                for z in (1.060, 1.620):
                    p = foot.lerp(head_, (z - foot.z) / (head_.z - foot.z))
                    bar(kit, "leg bracket", worn("Prop_SteelBlack"), [[(p.x + u, y, z + v) for u, v in ((-.0140, -.0120), (.0140, -.0120), (.0140, .0120), (-.0140, .0120))] for y in (-.0075, p.y)], lods, wear=False)
            # The spreader: a flat arm from each leg to a hub.
            hub = Vector((0., .190, .700))
            for foot, head_ in legs:
                t = (hub.z + .06 - foot.z) / (head_.z - foot.z)
                a = foot.lerp(head_, t)
                bar(kit, "spreader", metal, [[p + Vector((0., 0., w)) + side * u for u, w in ((-.0060, -.0008), (.0060, -.0008), (.0060, .0008), (-.0060, .0008))] for p, side in ((a, (hub - a).cross(Vector((0., 0., 1.))).normalized()), (hub, (hub - a).cross(Vector((0., 0., 1.))).normalized()))], lods, wear=False)
            if lv == 0: bar(kit, "spreader hub", black, [[hub + Vector((u, v, w)) for u, v in s.circle(.0130, 12)] for w in (-.0050, .0050)], lods, wear=False)
        bw, bh = .700, .900
        z0 = top - bh - .020
        plane = s.front(-.0100, 0., z0 + bh / 2.)
        bar(kit, "back board", "Prop_Hardboard", [[plane(u, v, w) for u, v in rounded(bw - 2. * i, bh - 2. * i, .0120, (3, 1, 1)[lv])] for w, i in ((-.0030, 0.), (.0026, 0.), (.0030, .0005))], lods, wear=lv == 0)
        tray = [(-.0052, z0 + .0160), (-.0068, z0 + .0160), (-.0072, z0 - .0100), (-.0100, z0 - .0116), (-.0680, z0 - .0116), (-.0722, z0 - .0080), (-.0730, z0 + .0120), (-.0708, z0 + .0156), (-.0722, z0 + .0164), (-.0750, z0 + .0130), (-.0744, z0 - .0100), (-.0690, z0 - .0132), (-.0062, z0 - .0132), (-.0052, z0 - .0120)] if lv == 0 else [(-.0052, z0 + .0160), (-.0072, z0 - .0100), (-.0700, z0 - .0116), (-.0730, z0 + .0156), (-.0750, z0 + .0130), (-.0690, z0 - .0132), (-.0052, z0 - .0120)]
        bar(kit, "tray", metal, along(tray, -bw / 2. - .0050, bw / 2. + .0050), lods, wear=False)
        pad(kit, lv, lods, top - .030, written, over, unity)
        zc = top - .030
        clamp = [(-.0236, zc - .0150), (-.0300, zc - .0146), (-.0330, zc - .0116), (-.0340, zc), (-.0330, zc + .0116), (-.0300, zc + .0146), (-.0236, zc + .0150), (-.0236, zc + .0100), (-.0280, zc + .0080), (-.0280, zc - .0080), (-.0236, zc - .0100)] if lv == 0 else [(-.0236, zc - .0150), (-.0330, zc - .0120), (-.0330, zc + .0120), (-.0236, zc + .0150)]
        bar(kit, "clamp bar", satin, along(clamp, -bw / 2. - .0100, bw / 2. + .0100), lods, wear=False)
        if lv < 2:
            for x in (-.280, .280):
                count = 24 if lv == 0 else 8
                face = s.front(-.0340, x, zc)
                rim = lambda r, w, notch=0.: [face((r - (notch if j % 2 else 0.)) * math.cos(2. * math.pi * j / count), (r - (notch if j % 2 else 0.)) * math.sin(2. * math.pi * j / count), w) for j in range(count)]
                rings = [rim(.0100, .0210), rim(.0140, .0206), rim(.0158, .0188, .0012), rim(.0160, .0060, .0012), rim(.0120, .0030), rim(.0100, 0.)] if lv == 0 else [rim(.0140, .0210), rim(.0160, .0180), rim(.0150, 0.)]
                Body().rings(rings).fill([(r * math.cos(2. * math.pi * j / count), r * math.sin(2. * math.pi * j / count)) for j in range(count) for r in ((.0100 if lv == 0 else .0140),)], [], face, .0210).made(kit, "clamp knob", black, lods, TOUCHED, wear=False)
    settle(kit, False)
    s.fits(kit, data, .0060)


def pad(kit, lv, lods, zc, written, over, unity):
    """The pad: a grey board behind, the sheets bound under a strip above, the last sheet coming forward at its foot."""
    atlas = "Prop_PaperAtlas"
    w, h, y0, y1 = .686, .864, -.0130, -.0230
    z0, z1 = zc - h, zc
    hw = w / 2.
    sides(kit, "pad edges", [([(-hw, y0, z1), (-hw, y0, z0), (-hw, y1, z0), (-hw, y1, z1)], (-1., 0., 0.)), ([(hw, y0, z1), (hw, y0, z0), (hw, y1, z0), (hw, y1, z1)], (1., 0., 0.)), ([(-hw, y0, z0), (hw, y0, z0), (hw, y1, z0), (-hw, y1, z0)], (0., 0., -1.)), ([(-hw, y0, z1), (hw, y0, z1), (hw, y1, z1), (-hw, y1, z1)], (0., 0., 1.))], lods, EDGES, .4)
    sheet = Body()
    layer = sheet.mesh.loops.layers.uv.new("UVMap")
    nu, nv = ((4, 9), (1, 3), (1, 1))[lv]
    u0, v0, u1, v1 = unity.rect("FLIP_WRITTEN") if written else unity.colour("paper")
    lift = lambda a, b: -(.0120 * max(0., .30 - b) ** 1.6 * 3. * (1. + .5 * (a - .5)) + .0008 * math.sin(3.3 * a + 5. * b)) if lv < 2 else 0.
    for i in range(nu):
        for j in range(nv):
            corners = [(i / nu, j / nv), ((i + 1) / nu, j / nv), ((i + 1) / nu, (j + 1) / nv), (i / nu, (j + 1) / nv)]
            face = sheet.mesh.faces.new([sheet.mesh.verts.new((-hw + w * a, y1 - .0006 + lift(a, b), z0 + h * b)) for a, b in corners])
            for loop, (a, b) in zip(face.loops, corners): loop[layer].uv = (u0 + (u1 - u0) * a, v0 + (v1 - v0) * b)
    # The sheet that comes forward has a reverse, and there is another one below it.
    c0, d0, c1, d1 = unity.colour("paper")
    fronts = list(sheet.mesh.faces) if lv < 2 else []
    for points in [[v.co + Vector((0., .0004, 0.)) for v in f.verts][::-1] for f in fronts] + [[Vector(p) for p in ((-hw, y1 + .0012, z0), (hw, y1 + .0012, z0), (hw, y1 + .0012, z1), (-hw, y1 + .0012, z1))]][:lv < 2]:
        for loop in sheet.mesh.faces.new([sheet.mesh.verts.new(p) for p in points]).loops: loop[layer].uv = ((c0 + c1) / 2., (d0 + d1) / 2.)
    tell(kit._new_object("pad front", sheet.mesh, atlas, "keep", "xz"), lods, wear=False)
    if not over: return
    # Sheets thrown over the top hang down behind, each rolled a little differently.
    thrown = Body()
    layer = thrown.mesh.loops.layers.uv.new("UVMap")
    for k in range(over) if lv < 2 else (over - 1,):
        r, drop, n = .0200 + .0030 * k, .42 + .06 * k, (9, 4, 2)[lv]
        yc = y1 - .0020 + r - .0010 * k
        path = [(yc - r * math.cos(math.pi * j / n), zc + .0120 + r * math.sin(math.pi * j / n)) for j in range(n + 1)]
        # They lie on the hinge, and below it on the third leg, which slopes away.
        lies, end = lambda z: max(.0555, .0500 + .317 * (zc - .0300 - z)) + .0030 * k, zc + .0120 - drop
        path += [(lies(z), z) for z in ((zc - .0200, zc - .0700) + tuple(zc - .0700 + (end - zc + .0700) * t for t in (.34, .67, 1.)) if lv == 0 else (zc - .0200, end))]
        for (ya, za), (yb, zb) in zip(path, path[1:]):
            for way in (1, -1):
                face = thrown.mesh.faces.new([thrown.mesh.verts.new(p) for p in ((-hw, ya, za), (hw, ya, za), (hw, yb, zb), (-hw, yb, zb))][::way])
                for loop in face.loops: loop[layer].uv = ((c0 + c1) / 2., (d0 + d1) / 2.)
    tell(kit._new_object("pages over", thrown.mesh, atlas, "keep", "xz"), lods, wear=False)


def build_FlipChartEasel(kit): easel(kit, "Kit_FlipChartEasel")
def build_FlipChartEasel_Written(kit): easel(kit, "Kit_FlipChartEasel_Written", True)
def build_FlipChartEasel_PagesOver(kit): easel(kit, "Kit_FlipChartEasel_PagesOver", True, 4)


# ---------------------------------------------------------------- steel shelving
def shelving(kit, form="A"):
    """Angle posts punched with keyholes, pan shelves with boxed edges hung on bolts, straps crossed behind and at the ends and riveted where
    they meet, a plastic shoe on every post."""
    data = start(kit, "Kit_SteelShelving")
    steel, dark, black = worn("Prop_SteelPutty"), "Plenum_Dark", worn("Prop_PlasticBlack")
    w, d, h = .914 / 2., .457 / 2., 2.134
    shelves = (.076, .483, .889, 1.295, 1.702, 2.108)
    for lv in (0, 1, 2):
        lods = str(lv)
        for sx in (-1., 1.):
            for sy in (-1., 1.):
                t, r = .0019, .0030
                angle = [(.038, 0.), (r, 0.), (.0009, .0009), (0., r), (0., .038), (t, .038), (t, r + .0010), (r + .0010, t), (.038, t)] if lv == 0 else [(.038, 0.), (0., 0.), (0., .038), (t, .038), (t, t), (.038, t)]
                bar(kit, "post leg", steel, [[(sx * (w - u), sy * (d - v), z) for u, v in angle] for z in (.004, h)], lods, wear=lv < 2)
                if lv < 2: block(kit, "foot", black, s.top(0., sx * (w - .0185), sy * (d - .0185)), (.0410, .0410, .0070), .0060, .0016, 1, lods)
                if lv == 2: continue
                holes = Body()
                pitch = .0381 * (1. if lv == 0 else 2.)
                for k in range(int((h - .070) / pitch)):
                    z = .040 + k * pitch
                    # A keyhole: wide above, narrow below.
                    shape = ((-.0038, .0030), (-.0038, .0068), (.0038, .0068), (.0038, .0030), (.0016, -.0006), (.0016, -.0068), (-.0016, -.0068), (-.0016, -.0006)) if lv == 0 else ((-.0030, .0068), (.0030, .0068), (.0030, -.0060), (-.0030, -.0060))
                    outer = ((s.front if sy < 0. else s.back)(sy * d), (w - .0220) * sx * (-sy)), ((s.right if sx > 0. else s.left)(sx * w), (d - .0220) * sy * sx)
                    # From the front one looks at the insides of the far posts, and the holes go through.
                    inner = ((s.front(d - t), (w - .0220) * sx),) * (sy > 0.) + (((s.left if sx > 0. else s.right)(sx * (w - t)), (d - .0220) * sy * -sx),)
                    for plane, u in outer + inner:
                        face = holes.mesh.faces.new([holes.mesh.verts.new(plane(u + a, z + b, .0002)) for a, b in shape][::-1])
                        face.normal_update()
                        if face.normal.dot(plane(0., 0., 1.) - plane(0., 0., 0.)) < 0.: face.normal_flip()
                holes.made(kit, "post holes", dark, lods, wear=False)
        for k, z in enumerate(shelves): pan(kit, lv, lods, steel, w - .0020, d - .0020, z, (.0034 if form == "B" and k == 2 else .0010), k)
        if lv < 2: straps(kit, lv, lods, steel, w, d, h)
    s.fits(kit, data, .0045)
    if form == "B":
        # Somebody kept order here once: cards in holders on the shelves' edges, a strip of tape.
        stuck, front = Stuck(kit, [("0", 0), ("1", 2)], "shelving B"), s.front(-d + .0019)
        for x, k in ((-.26, 1), (.05, 2), (.27, 3)): stuck.sheet(front, (x, shelves[k] - .0165), (.0760, .0240), 0., CARD, 0., name="shelf card")
        stuck.tape(front, -.10, shelves[3] - .0160, 1.2)
    settle(kit)


def pan(kit, lv, lods, steel, w, d, z, sag, k):
    """A shelf: a deck that gives a little under its load, edges folded down, in and up again, two bolts at each corner."""
    fold = .0320
    if lv == 2:
        bar(kit, "shelf deck", steel, along([(-d, z), (-d, z - fold), (d, z - fold), (d, z)], -w, w), lods, wear=False)
        return
    front = [(-d + .0110, z - fold + .0060), (-d + .0110, z - fold), (-d + .0010, z - fold), (-d, z - fold + .0010), (-d, z - .0012), (-d + .0012, z)] if lv == 0 else [(-d + .0080, z - fold), (-d, z - fold), (-d, z - .0008), (-d + .0008, z)]
    section = front + [(-y, v) for y, v in front[::-1]] + [(d - .0014, z - .0012), (-d + .0014, z - .0012)]
    rings = []
    for x in ((-w, -.60 * w, 0., .60 * w, w) if lv == 0 else (-w, w)):
        give = sag * (1. - (x / w) ** 2)
        rings.append([(x, y, v - (give if v > z - .0014 and abs(y) < d - .0013 else give * .35)) for y, v in section])
    bar(kit, "shelf deck", steel, rings, lods)
    for sx in (-1., 1.): bar(kit, "shelf flange", steel, [[(sx * u, y, v) for u, v in ((w - .0012, z - .0014), (w, z - .0004), (w, z - fold), (w - .0100, z - fold), (w - .0100, z - fold + .0012), (w - .0012, z - fold + .0012))] for y in (-d + .0030, d - .0030)], lods, wear=False)
    if lv: return
    for sx in (-1., 1.):
        for sy in (-1., 1.):
            plane = (s.front if sy < 0. else s.back)(sy * (d + .0020))
            for drop in (.0100, .0240): head(kit, "shelf bolt", steel, plane, ((w - .0200) * sx * (-sy), z - drop), .0052, .0032, lods)


def straps(kit, lv, lods, steel, w, d, h):
    z0, z1, wide, t = .100, h - .100, .0125, .0016
    sets = [(s.back(d), w - .0200, 0.)] + [((s.right if sx > 0. else s.left)(sx * w), d - .0200, 0.) for sx in (-1., 1.)]
    for plane, reach, _ in sets:
        for way, out in ((1., .0004), (-1., .0022)):
            a, b = (-way * reach, z0), (way * reach, z1)
            long = math.hypot(b[0] - a[0], b[1] - a[1])
            ux, uz = (b[0] - a[0]) / long, (b[1] - a[1]) / long
            # A flat strap, its ends round, pulled tight but never quite straight.
            stations = (-.0100, -.0070, .30 * long, .5 * long, .70 * long, long + .0070, long + .0100) if lv == 0 else (-.0080, long + .0080)
            rings = []
            for q in stations:
                half = wide * (.45 if lv == 0 and (q < -.0080 or q > long + .0080) else 1.)
                bow = .0006 * math.sin(math.pi * min(1., max(0., q / long)))
                rings.append([plane(a[0] + ux * q - uz * v, a[1] + uz * q + ux * v, out + bow + o) for v, o in ((-half, 0.), (half, 0.), (half, t), (-half, t))])
            bar(kit, "sway strap", steel, rings, lods, wear=False)
            if lv == 0:
                for p in (a, b): head(kit, "strap bolt", steel, lambda u, v, o=0., base=out + t: plane(u, v, base + o), p, .0052, .0030, lods)
        if lv == 0: head(kit, "strap rivet", steel, lambda u, v, o=0.: plane(u, v, .0044 + o), (0., (z0 + z1) / 2.), .0050, .0016, lods, 10)


def build_SteelShelving(kit): shelving(kit, "A")
def build_SteelShelving__B(kit): shelving(kit, "B")
