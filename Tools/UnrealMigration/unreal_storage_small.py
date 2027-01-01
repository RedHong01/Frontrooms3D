"""The small things on the desks and walls, for the Unreal build only: ring binders, clipboards, the notice board, the blotter, and what lies
on and hangs behind the guard's counter of about 1990.

Every sheet with print on it is Unity's own, to the last corner: the game writes dates on them and translates them. Around them the things
are built the way they were made. Unity's sizes and places stay (Tools/Blender/frontrooms_kit/assets/{binders,clipboard,station_desk_small,
key_cabinet_putty,register_book,security_letters}.py). Blender axes: -y is the front, z up.
"""
import copy
import importlib
import math
import random

import bmesh
import bpy
from mathutils import Matrix, Vector

import kitlib
import unreal_shapes as s
from unreal_computers import paper
from unreal_shapes import Body, rounded, tell
from unreal_storage import bar, upright
from unreal_storage_files import lock, register
from unreal_wear import EDGES, PAGE, PLAIN, TOUCHED, own, use, worn

MODELS = {"binders": ("Kit_Binders", "AB"), "clipboard": ("Kit_Clipboard", "A"), "clipboard_wall": ("Kit_Clipboard_Wall", "A"), "notice_board": ("Kit_NoticeBoard", "A"),
          "desk_blotter": ("Kit_DeskBlotter", "A"), "key_cabinet_putty": ("Kit_KeyCabinet_Putty", "A"), "register_book": ("Kit_RegisterBook", "A"),
          "security_letters": ("Kit_SecurityLetters", "A"), "tent_card": ("Kit_TentCard", "A"), "binder_post_orders": ("Kit_BinderPostOrders", "A")}
SMOOTH_ANGLE, REFINE = 32.0, False


def start(kit, base):
    import _station_common as sc
    register()
    sc.register()
    kitlib.register_slot("Prop_Vinyl", (.035, .033, .030), .5)
    kitlib.register_slot("Prop_Hardboard", (.16, .085, .045), .6)
    use(kit)
    data = s.dress(kit, base)
    for key in ("paperCells", "text", "inspect_note", "station"):
        if key in data: kit.meta[key] = data[key]
    return data


def printed(kit, script, names, lods):
    """The printed sheets of Unity's model, as they are, at the given levels."""
    before, meta = list(kit.parts), copy.deepcopy(kit.meta)
    importlib.import_module(script).build(kit)
    kit.meta = meta
    kit.__dict__.pop("make_lod1", None)
    for part in [p for p in kit.parts if p not in before]:
        if part.name.split(".")[0] not in names:
            kit.parts.remove(part)
            bpy.data.objects.remove(part)
            continue
        for key in ("fr_lod1_drop", "fr_lod2_drop"):
            if key in part: del part[key]
        tell(part, lods, wear=False)


def blank(kit, name, quads, lods):
    """Bare card in the finish of the printed sheets: it takes its colour from the blank sheet of their picture."""
    import _station_common as sc
    u0, v0, u1, v1 = sc.paper_rect("sheet_blank")
    mesh = bmesh.new()
    layer = mesh.loops.layers.uv.new("UVMap")
    for points in quads:
        face = mesh.faces.new([mesh.verts.new(p) for p in points])
        for loop, (a, b) in zip(face.loops, ((.3, .3), (.5, .3), (.5, .5), (.3, .5))): loop[layer].uv = (u0 + (u1 - u0) * a, v0 + (v1 - v0) * b)
    return tell(kit._new_object(name, mesh, sc.PAPER, "keep", "xz"), lods, wear=False)


def sides(kit, name, pieces, lods, kind=EDGES, number=.5, slot=None):
    """The edges of a pile of paper: (four points, along, up) with the lengths in metres; lines run along the first side."""
    mesh = bmesh.new()
    layer = mesh.loops.layers.uv.new("UVMap")
    for points, towards in pieces:
        a, b, c, d = [Vector(p) for p in points]
        long, high = (b - a).length, (d - a).length
        uvs = [(0., 1.), (long, 1.), (long, 1. - high), (0., 1. - high)]
        if (b - a).cross(c - a).dot(Vector(towards)) < 0.: points, uvs = points[::-1], uvs[::-1]
        face = mesh.faces.new([mesh.verts.new(p) for p in points])
        for loop, t in zip(face.loops, uvs): loop[layer].uv = t
    return tell(kit._new_object(name, mesh, slot or worn("Prop_PlasticWhite"), "keep", "xz"), lods, kind, number, wear=False)


def rod(kit, name, slot, a, b, radius, sides_, lods, kind=None):
    return s.cable(kit, name, slot, [a, b], radius, sides_, lods, kind)


# ---------------------------------------------------------------- ring binders
TALL, DEEP = .290, .270
CLOTH = "Prop_FabricTeal"


def cover(kit, name, slot, plane, size, lv, lods, number, thick=.0030):
    """Board between two sheets of vinyl: they are welded to one another along the rim, and the board stands out inside that seam."""
    w, h = size
    flat = lambda inset, out: [plane(u, v, out) for u, v in rounded(w - 2. * inset, h - 2. * inset, max(.0035 - inset * .4, .0008), 1)]
    if lv == 0:
        rings = [flat(.0042, thick / 2.), flat(.0034, thick / 2. - .0005), flat(.0031, .0008), flat(.0003, .0006), flat(.0003, -.0007), flat(.0040, -thick / 2.)]
        body = Body().rings(rings)
        for out, side in ((thick / 2., 1.), (-thick / 2., -1.)):
            face = body.mesh.faces.new([body.mesh.verts.new(p) for p in flat(.0042 if side > 0. else .0040, out)][::int(side)])
            face.normal_update()
        return body.made(kit, name, slot, lods, number=number, wear=False)
    return bar(kit, name, slot, [flat(0., -thick / 2.), flat(0., thick / 2.)], lods, wear=False, number=number)


def binder(kit, width, slot, fill, label, tabs, seed, lods="0"):
    """One binder in its own place: the spine in front, its middle on x = 0, standing on z = 0. Returns its parts."""
    import _storage_labels as labels
    first, dice = len(kit.parts), random.Random(seed)
    dark = "Prop_Vinyl" if slot == "Prop_Vinyl" else worn(CLOTH)
    hw, y0, y1, number = width / 2., -DEEP / 2., DEEP / 2., own("binder", seed)
    mid = TALL / 2.
    # Two covers and a spine, each a board of its own; between them the vinyl is only a hinge.
    for sx in (-1., 1.):
        plane = (s.right if sx > 0. else s.left)(sx * (hw - .0015), (y0 + .0055 + y1) / 2., mid)
        cover(kit, "cover", dark, plane, (DEEP - .0055, TALL), 0, lods, number)
        hinge = [(sx * (hw - .0003), y0 + .0065), (sx * (hw - .0010), y0 + .0036), (sx * (hw - .0034), y0 + .0012), (sx * (hw - .0066), y0 + .0006), (sx * (hw - .0066), y0 + .0017), (sx * (hw - .0040), y0 + .0023), (sx * (hw - .0021), y0 + .0043), (sx * (hw - .0014), y0 + .0065)]
        bar(kit, "hinge", dark, upright(hinge, .0006, TALL - .0006), lods, wear=False, number=number)
    front = s.front(y0 + .0015, 0., mid)
    cover(kit, "spine", dark, front, (width - .0086, TALL - .0006), 0, lods, number)
    # The pages: a block that was never squared, sheet protectors that stand higher, dividers with tabs.
    inner = width - .0070
    left, z = -inner / 2. + .0006, .0042
    leaves = [(.72 * fill * inner, .226, .279, 0.), (.22 * fill * inner, .232, .284, .0015)]
    for k, (thick, long, high, lift) in enumerate(leaves):
        a, b, f, g = left, left + thick, y0 + .0245 + dice.uniform(-.001, .001), y0 + .0245 + long
        lo, hi, lean = z + lift, z + lift + high, dice.uniform(.0006, .0022)
        c, d = a + lean, b + lean
        # Lines run along the sheets, so the first side of each face does too.
        sides(kit, "pages", [([(c, f, hi), (c, g, hi), (d, g, hi), (d, f, hi)], (0., 0., 1.)), ([(a, g, lo), (c, g, hi), (d, g, hi), (b, g, lo)], (0., 1., 0.)), ([(a, f, lo), (c, f, hi), (d, f, hi), (b, f, lo)], (0., -1., 0.))], lods, number=own(f"pages {seed}", k))
        # The cover stands away from them, and one looks down on the first sheet and on the last.
        sides(kit, "outer sheet", [([(b, f, lo), (b, g, lo), (d, g, hi), (d, f, hi)], (1., 0., 0.)), ([(a, f, lo), (a, g, lo), (c, g, hi), (c, f, hi)], (-1., 0., 0.))], lods, PLAIN, own(f"pages {seed}", k))
        sides(kit, "pages", [([(a, f, lo), (a, g, lo), (b, g, lo), (b, f, lo)], (0., 0., -1.))], lods, number=own(f"pages {seed}", k))     # where a binder lies
        left = b + .0004
    for k in range(tabs):
        x, at = -inner / 2. + .0006 + dice.uniform(.15, .80) * fill * inner, y0 + .0245 + .226
        t = .058 + k * .058
        bar(kit, "index tab", worn("Prop_PlasticWhite"), [[(x + u, v, w) for v, w in ((at - .004, t), (at + .0095, t + .002), (at + .0125, t + .005), (at + .0125, t + .030), (at + .0095, t + .033), (at - .004, t + .035))] for u in (0., .0006)], lods, wear=False)
    # The plate on the spine with its rings, seen from above between spine and pages.
    plate = [(-.0095, y0 + .0030), (-.0060, y0 + .0058), (.0060, y0 + .0058), (.0095, y0 + .0030)]
    bar(kit, "ring plate", "Prop_Chrome", upright(plate, .0120, TALL - .0120), lods, wear=False)
    reach = min(hw - .0055, .0240)
    for z_ in (.0372, .1450, .2528):
        arc = [(reach * math.cos(a) * .92, y0 + .0060 + .0215 + .0245 * math.sin(a), z_) for a in (math.radians(-118. - 304. * k / 8.) for k in range(9))]
        s.cable(kit, "ring", "Prop_Chrome", arc, .0016, 4, lods)
    # What is on the spine: a slip behind clear vinyl or a typed card, and on a wide one the hole for a finger.
    cell, portrait = label
    lz, face = .205, y0 - .0004
    if portrait:
        w = width - .0160
        card = labels.card(kit, cell, w, w / .394, (0., face, lz), crop=False, name="spine insert")
        pocket = (w + .0030, w / .394 + .0030)
    else:
        w = min(.034, width - .012)
        card = labels.card(kit, cell, w, w / 2.4, (0., face, lz), name="spine card")
        pocket = (w + .0024, w / 2.4 + .0024)
    tell(card, lods, wear=False)
    plane = s.front(y0, 0., lz)
    ring = lambda a, b, r, out: [plane(u, v, out) for u, v in rounded(a, b, r, 1)]
    Body().rings([ring(pocket[0] - .0016, pocket[1] - .0016, .0008, .0002), ring(pocket[0] - .0010, pocket[1] - .0010, .0010, .0009), ring(pocket[0] + .0004, pocket[1] + .0004, .0012, .0009), ring(pocket[0] + .0012, pocket[1] + .0012, .0014, 0.)]).made(kit, "label pocket", dark, lods, number=number, wear=False)
    if width > .0440:
        plane = s.front(y0, 0., .0720)
        ring = lambda r, out: [plane(u, v, out) for u, v in s.circle(r, 14)]
        Body().rings([ring(.0094, -.0010), ring(.0096, .0009), ring(.0110, .0014), ring(.0128, .0001)]).made(kit, "finger ring", "Prop_Chrome", lods, TOUCHED, wear=False)
        Body().fill(s.circle(.0095, 14), [], plane, .0001).made(kit, "finger hole", "Prop_Vinyl", lods, wear=False)
    return kit.parts[first:]


def binders(kit, form):
    import binders as unity
    data = start(kit, "Kit_Binders")
    rng, x, placed = random.Random(4), 0., []
    V, C = "Prop_Vinyl", CLOTH
    # Unity's row; in the other form the same five stand the other way round, and each has changed its place.
    standing = ((.050, V, .92, (8, True), 0), (.045, C, .80, (6, False), 3), (.060, V, .95, (9, True), 0), (.040, V, .70, (4, False), 2)) if form == "A" else ((.045, V, .62, (5, False), 2), (.050, C, .90, (7, False), 0), (.040, V, .55, (4, False), 0), (.060, C, .93, (9, True), 3))
    last = (.050, C, .85, (7, False), 0) if form == "A" else (.050, V, .74, (8, True), 0)
    for i, (w, slot, fill, label, tabs) in enumerate(standing):
        parts = binder(kit, w, slot, fill, label, tabs, 10 + i + 40 * (form == "B"))
        yaw = rng.uniform(-.5, .5) if i < 3 else 0.
        placed.append((parts, Matrix.Translation((x + w / 2., rng.uniform(-.004, .004), 0.)) @ Matrix.Rotation(math.radians(yaw), 4, "Z")))
        x += w + unity.GAP
    w, slot, fill, label, tabs = last
    tilt = math.radians(unity.LEAN_DEG)
    pivot = x - unity.GAP + TALL * math.sin(tilt) + .0010
    parts = binder(kit, w, slot, fill, label, tabs, 20 + 40 * (form == "B"))
    placed.append((parts, Matrix.Translation((pivot, .003, 0.)) @ Matrix.Rotation(-tilt, 4, "Y") @ Matrix.Translation((w / 2., 0., 0.))))
    length = pivot + w * math.cos(tilt)
    for parts, m in placed:
        for part in parts: part.matrix_basis = Matrix.Translation((-length / 2., 0., 0.)) @ m @ part.matrix_basis
    bpy.context.view_layer.update()
    s.fits(kit, data, .0042)


def build_Binders(kit): binders(kit, "A")
def build_Binders__B(kit): binders(kit, "B")


def build_BinderPostOrders(kit):
    data = start(kit, "Kit_BinderPostOrders")
    printed(kit, "binder_post_orders", ("spine card",), "01")
    w, d, t = .290, .300, .048
    dark = "Prop_Vinyl"
    for lv in (0, 1):
        lods = str(lv)
        for z in (.0015, t - .0015): cover(kit, "cover", dark, s.top(z, .0030, 0.), (w - .0062, d), lv, lods, .3)
        # The spine lies to the left; the card is in a pocket on it.
        cover(kit, "spine", dark, s.left(-w / 2. + .0015, 0., t / 2.), (d - .0006, t - .0086), lv, lods, .3)
        for sz in (-1., 1.):
            z = t / 2. + sz * (t / 2. - .0003)
            line = [(-w / 2. + .0066, z), (-w / 2. + .0036, z - sz * .0007), (-w / 2. + .0012, z - sz * .0031), (-w / 2. + .0005, z - sz * .0066), (-w / 2. + .0017, z - sz * .0066), (-w / 2. + .0023, z - sz * .0037), (-w / 2. + .0043, z - sz * .0018), (-w / 2. + .0066, z - sz * .0011)]
            bar(kit, "hinge", dark, [[(x, y, v) for x, v in line] for y in (-d / 2. + .0006, d / 2. - .0006)], lods, wear=False)
        x0, x1 = -w / 2. + .0250, w / 2. - .0120
        for k, (z0, z1, grow) in enumerate(((.0032, .0250, 0.), (.0252, t - .0036, .0035))):
            y = .1400 + grow * .4
            sides(kit, "pages", [([(x0, -y, z0), (x1 + grow, -y, z0), (x1 + grow, -y, z1), (x0, -y, z1)], (0., -1., 0.)), ([(x0, y, z0), (x1 + grow, y, z0), (x1 + grow, y, z1), (x0, y, z1)], (0., 1., 0.)), ([(x1 + grow, -y, z0), (x1 + grow, y, z0), (x1 + grow, y, z1), (x1 + grow, -y, z1)], (1., 0., 0.)),
                                 ([(x0, -y, z0), (x0, y, z0), (x0, y, z1), (x0, -y, z1)], (-1., 0., 0.))], lods, number=own("post orders", k))
        if lv == 0:
            bar(kit, "ring plate", "Prop_Chrome", [[(x, y, z) for x, z in ((-w / 2. + .0030, t / 2. - .0095), (-w / 2. + .0060, t / 2. - .0060), (-w / 2. + .0060, t / 2. + .0060), (-w / 2. + .0030, t / 2. + .0095))] for y in (-.132, .132)], lods, wear=False)
            for y in (-.108, 0., .108):
                arc = [(-w / 2. + .0275 + .0240 * math.sin(a), y, t / 2. + .0185 * math.cos(a)) for a in (math.radians(-152. + 304. * k / 11.) for k in range(12))]
                s.cable(kit, "ring", "Prop_Chrome", arc, .0016, 5, lods)
            plane = s.left(-w / 2., 0., t / 2.)
            ring = lambda a, b, r, out: [plane(u, v, out) for u, v in rounded(a, b, r, 1)]
            Body().rings([ring(.2014, .0354, .0006, .0001), ring(.2020, .0360, .0008, .0008), ring(.2034, .0374, .0010, .0008), ring(.2042, .0382, .0012, 0.)]).made(kit, "label pocket", dark, lods, wear=False)
    s.fits(kit, data)


# ---------------------------------------------------------------- clipboards
def clipboard(kit, name, script, wall):
    """Hardboard, and a clip: a plate held by two rivets, a jaw that turns on a pin, a lever that is bent up for the thumb.
    Unity's board is set half its length too high, so its clip sits in the middle and the sheet hangs over the end. The sheets are right
    (the game writes on them), so here the board lies under the sheets, and the jaw holds no more than their blank upper margin."""
    data = start(kit, name)
    printed(kit, script, ("under sheet", "top sheet"), "01")
    wide, top, low, thick = .229, .1895, -.1285, .003
    plane = s.front(-.004, 0., 1.12) if wall else s.top(0., 0., -.159)
    middle, high = (top + low) / 2., top - low
    for lv in (0, 1):
        lods, n = str(lv), (5, 2)[lv]
        outline = lambda inset: rounded(wide - 2. * inset, high - 2. * inset, .0120 - inset, n, (0., middle))
        body = Body().rings(s.bevel(plane, outline, .0008, (2, 1)[lv], thick) + [[plane(u, v, .0006) for u, v in outline(0.)], [plane(u, v, 0.) for u, v in outline(.0006)]], close=True)
        body.fill(lambda d: outline(.0008 + d), [], plane, thick)
        body.made(kit, "hardboard", "Prop_Hardboard", lods)
        u_c = .158
        on = lambda u, v, out: plane(u, v, thick + out)
        metal = "Prop_Chrome"
        base = lambda inset: rounded(.0640 - 2. * inset, .0300 - 2. * inset, .0030 - inset, 2, (0., u_c + .0015))
        Body().rings(s.bevel(on, base, .0005, 1, .0012) + [[on(u, v, 0.) for u, v in base(0.)]]).fill(base(.0005), [], on, .0012).made(kit, "clip base", metal, lods, wear=False)
        # The jaw: pressed from one sheet, down on the paper in front, over the pin, up to the lever.
        line = [(-.0205, .0026), (-.0198, .0018), (-.0186, .0017), (-.0175, .0026), (-.0160, .0062), (-.0120, .0092), (-.0040, .0100), (.0030, .0094), (.0080, .0086), (.0150, .0092), (.0205, .0108), (.0222, .0106)]
        if lv: line = line[::2] + line[-1:]
        under = [(v + .0003, w - .0009) for v, w in line[::-1]]
        loop = line + under
        def width(v): return .0510 if v < -.0100 else .0510 - (.0510 - .0270) * min(1., (v + .0100) / .0120) if v < .0160 else .0270 - .0035 * (v - .0160) / .0062
        bar(kit, "clip jaw", metal, [[on(side * width(v), u_c + v, w) for v, w in loop] for side in (-1., 1.)], lods, TOUCHED, wear=False)
        if lv == 0:
            for side in (-1., 1.):
                bar(kit, "clip ear", metal, [[on(side * x, u_c + v, w) for v, w in ((-.0040, .0010), (.0055, .0010), (.0055, .0082), (.0020, .0094), (-.0040, .0092))] for x in (.0240, .0250)], lods, wear=False)
                spring = [on(side * (.0070 + .0090 * k / 24.), u_c + .0008 + .0032 * math.cos(k * 1.5708), .0052 + .0032 * math.sin(k * 1.5708)) for k in range(25)]
                s.cable(kit, "clip spring", metal, spring, .0006, 4, lods)
                cap = lambda r, w: [on(u, v, w) for u, v in s.circle(r, 12, (side * .0225, u_c + .0115))]
                Body().rings([cap(.0010, .0026), cap(.0024, .0022), cap(.0032, .0012)]).fill(s.circle(.0010, 12, (side * .0225, u_c + .0115)), [], on, .0026).made(kit, "rivet", metal, lods, wear=False)
            rod(kit, "clip pin", metal, on(-.0262, u_c + .0008, .0052), on(.0262, u_c + .0008, .0052), .0014, 8, lods)
        if wall and lv == 0:
            at = (0., u_c + .0190)
            rod(kit, "nail shank", metal, plane(at[0], at[1], -.0015), plane(at[0], at[1], .0135), .0015, 7, lods)
            head = lambda r, w: [plane(u, v, w) for u, v in s.circle(r, 12, at)]
            Body().rings([head(.0030, .0146), head(.0034, .0141), head(.0034, .0134)]).fill(s.circle(.0030, 12, at), [], plane, .0146).made(kit, "nail head", metal, lods, wear=False)
    s.fits(kit, data)


def build_Clipboard(kit): clipboard(kit, "Kit_Clipboard", "clipboard", False)
def build_Clipboard_Wall(kit): clipboard(kit, "Kit_Clipboard_Wall", "clipboard_wall", True)


# ---------------------------------------------------------------- notice board, blotter, tent card
def build_NoticeBoard(kit):
    """Cork on fibreboard in an aluminium frame that is mitred at its corners; flat steel tacks."""
    import station_desk_small as unity
    data = start(kit, "Kit_NoticeBoard")
    printed(kit, "notice_board", ("notice_a", "notice_b", "notice_c", "notice_d"), "012")
    w, h, yc = .60, .45, 1.425
    metal, front = "Prop_Aluminium", s.front(0., 0., yc)
    notices = ((-.15, .06, .1953), (.12, .08, .10), (.13, -.10, .14), (-.17, -.12, .08))         # where Unity hung them, and how high they are
    for lv in (0, 1, 2):
        lods = str(lv)
        bar(kit, "cork", "Prop_Cork", [[front(u, v, out) for u, v in rounded(w - .016, h - .016, .0005, 1)] for out in (.0005, .0080)], lods, wear=False)
        # A frame's section, from the cork over its face to the wall; its four bars meet in a fine line.
        line = [(.0140, .0060), (.0140, .0112), (.0132, .0120), (.0046, .0140), (.0020, .0138), (.0006, .0126), (0., .0108), (0., 0.), (.0140, 0.)] if lv == 0 else [(.0140, .0060), (.0135, .0120), (.0030, .0140), (0., .0115), (0., 0.), (.0140, 0.)]
        gap = .00012 if lv == 0 else 0.
        for turn in range(4):
            c, t = ((1, 0), (0, 1), (-1, 0), (0, -1))[turn]
            long, high = (w, h) if turn % 2 == 0 else (h, w)
            ring = lambda side: [front(x * c - y * t, x * t + y * c, out) for x, y, out in ((side * (long / 2. - d - gap), -high / 2. + d, out) for d, out in line)]
            bar(kit, "frame", metal, [ring(-1.), ring(1.)], lods, wear=False)
        if lv == 2: continue
        # Over Unity's notices, which are bars instead of lines, hang typed ones of the same size; spare tacks wait in a corner.
        for k, (x, y, nh) in enumerate(notices):
            nw, turn = (.1512, .14, .10, .12)[k], (-2.5, 2., -1.5, 1.)[k]
            paper(kit, "notice", front, (-x, y), (nw + .0016, nh + .0016), turn, worn("Prop_PlasticWhite"), lods, lv, PAGE, own("guard room notice", k), .0045 if lv == 0 else 0., .0086, .216 / nw)
        tacks = [((-x, yc + y + nh / 2. - .008), .0050) for x, y, nh in notices]
        tacks += [((.262, yc + .186), .0050), (( .248, yc + .190), .0050), ((.257, yc + .172), .0050), ((.236, yc + .178), .0050)]
        if lv == 0:
            # The holes of what hung here before.
            dice, holes = random.Random("holes"), Body()
            for _ in range(46):
                u, v = dice.uniform(-.27, .27), dice.uniform(-.19, .19)
                holes.fill(s.circle(.0007, 5, (u, v)), [], front, .0081)
            holes.made(kit, "pin hole", worn("Prop_PlasticBlack"), lods, wear=False)
        for (x, z), r in tacks:
            at, n = (x, z - yc), (12, 7)[lv]
            ring = lambda k, out: [front(u, v, out) for u, v in s.circle(r * k, n, at)]
            Body().rings([ring(.30, .0108), ring(.72, .0104), ring(.97, .0095), ring(1., .0090), ring(.96, .0084)][:: (1, 2)[lv]]).fill(s.circle(r * .30, n, at), [], front, .0108).made(kit, "push pin", "Prop_Chrome", lods, wear=False)
    s.fits(kit, data)


def build_DeskBlotter(kit):
    """A pad of blotting paper in two padded ends, and a sheet of glass on clear bumpers over it."""
    data = start(kit, "Kit_DeskBlotter")
    printed(kit, "desk_blotter", ("phone list",), "01")
    w, d = .56, .40
    up, vinyl = s.top(0.), "Prop_Vinyl"
    for lv in (0, 1):
        lods = str(lv)
        bar(kit, "backing", vinyl, [[up(u, v, z) for u, v in rounded(w - .004, d, .004, (2, 1)[lv])] for z in (0., .0016)], lods, wear=False)
        for inset, z0, z1 in ((.0016, .0016, .0032), (.0030, .0032, .0040)):
            bar(kit, "blotter pad", "Prop_Paper", [[up(u, v, z) for u, v in rounded(w - .010, d - 2. * inset, .002, 1)] for z in (z0, z1)], lods, wear=False)
        for sx in (-1., 1.):
            # An end: padded, folded over the sheets, with a welded seam along its inner edge.
            x = sx * (w / 2. - .0300)
            line = [(-.0300, .0050), (-.0296, .0056), (-.0278, .0058), (-.0262, .0054), (-.0250, .0057), (-.0200, .0060), (.0230, .0060), (.0280, .0052), (.0298, .0034), (.0300, .0018), (.0294, .0003), (.0280, 0.), (-.0300, .0041)]
            if lv: line = [(-.0300, .0056), (.0230, .0060), (.0296, .0040), (.0300, .0010), (.0280, 0.), (-.0300, .0041)]
            bar(kit, "vinyl end", vinyl, [[(x + sx * u, v, z) for u, z in line] for v in (-d / 2. - .0018, d / 2. + .0018)], lods, wear=False)
        # Ground edges; where the glass lies on its bumpers a shadow runs round it.
        gx, n = -.12, (3, 1)[lv]
        ring = lambda inset, z: [up(u, v, z) for u, v in rounded(.30 - 2. * inset, .36 - 2. * inset, .006 - inset, n, (gx, 0.))]
        glass = Body().rings([ring(.0011, .0105), ring(0., .0094), ring(0., .0056), ring(.0011, .0045)])
        for z, way in ((.0105, 1.), (.0045, -1.)):
            glass.mesh.faces.new([glass.mesh.verts.new(p) for p in ring(.0011, z)][::int(way)])
        glass.made(kit, "desk glass", "Prop_Glass", lods, wear=False)
    s.fits(kit, data)


def build_TentCard(kit):
    """Heavy card, scored and folded, its feet turned in to hold it open."""
    data = start(kit, "Kit_TentCard")
    printed(kit, "tent_card", ("tent leaf",), "01")
    w, a = .20, math.radians(18.)
    top, foot, t = .09 * math.cos(a), .0278115, .0006
    for lods in ("0", "1"):
        quads = []
        for sy in (-1., 1.):
            # A leaf behind the printed face: its back and its four cut edges.
            out = Vector((0., sy * math.cos(a), math.sin(a)))
            line = [Vector((sx * w / 2., sy * y, z)) - out * .0001 for sx, y, z in ((-1., foot, 0.), (1., foot, 0.), (1., 0., top), (-1., 0., top))]
            back = [p - out * t for p in line]
            quads.append(back[::1] if sy > 0. else back[::-1])
            for i in range(4):
                j = (i + 1) % 4
                quad = [line[i], line[j], back[j], back[i]]
                quads.append(quad if sy > 0. else quad[::-1])
            if lods == "0":
                # The foot that is turned in.
                near, far = sy * (foot - .0006), sy * (foot - .0150)
                strip = [Vector((-w / 2. + .001, near, .0006)), Vector((w / 2. - .001, near, .0006)), Vector((w / 2. - .004, far, .0012)), Vector((-w / 2. + .004, far, .0012))]
                quads += [strip, strip[::-1]]
        part = blank(kit, "tent back", quads, lods)
        rod(kit, "fold", part.data.materials[0].name, Vector((-w / 2., 0., top + .0001)), Vector((w / 2., 0., top + .0001)), .0006, 6, lods)
        kit.parts[-1]["fr_uv"] = "keep"
        copy_uv(kit.parts[-1], part)
    # Unity prints the leaf toward the guard too, turned over, so that it reads as mirror writing. Here that side is bare card.
    for leaf in [p for p in kit.parts if p.name.startswith("tent leaf") and sum((p.matrix_basis @ v.co).y for v in p.data.vertices) > 0.]:
        leaf["fr_uv"] = "keep"
        if "fr_uv_rect" in leaf: del leaf["fr_uv_rect"]
        copy_uv(leaf, part)
        for loop, like in zip(leaf.data.uv_layers[0].data, part.data.uv_layers[0].data[:4], strict=True): loop.uv = like.uv
    s.fits(kit, data)


def copy_uv(part, like):
    """A part without a picture of its own takes one point of another's."""
    spot = like.data.uv_layers[0].data[0].uv[:]
    layer = part.data.uv_layers.new(name="UVMap") if not part.data.uv_layers else part.data.uv_layers[0]
    for loop in layer.data: loop.uv = spot


# ---------------------------------------------------------------- the key cabinet, the register, the letters
def build_KeyCabinet_Putty(kit):
    """A drawn steel box on the wall and a pan door on a piano hinge: a pin lock with a plate, a pressed pull, three ribs, a card in a frame."""
    data = start(kit, "Kit_KeyCabinet_Putty")
    printed(kit, "key_cabinet_putty", ("key control card",), "012")
    putty, chrome, black = worn("Prop_SteelPutty"), "Prop_Chrome", worn("Prop_PlasticBlack")
    W, H, Z = .36, .46, 1.47
    front = s.front(0., 0., Z)
    for lv in (0, 1, 2):
        lods, n = str(lv), (4, 2, 1)[lv]
        box = lambda inset, out: [front(u, v, out) for u, v in rounded(W - 2. * inset, H - 2. * inset, max(.0050 - inset, .0008), n)]
        # The box: round edges, a folded rim towards the door, a dark gap between.
        rim = [box(.0100, .0670), box(.0012, .0676), box(.0004, .0670), box(0., .0655), box(0., .0030), box(.0016, 0.)] if lv == 0 else [box(.0100, .0670), box(0., .0676), box(0., 0.)]
        Body().rings(rim).made(kit, "cabinet body", putty, lods)
        bar(kit, "door gap", black, [box(.0060, .0600), box(.0060, .0700)], lods, wear=False)
        pan = lambda inset, out: [front(u, v, out) for u, v in rounded(W - .004 - 2. * inset, H - .004 - 2. * inset, max(.0060 - inset, .0008), n)]
        steps = (3, 1, 1)[lv]
        door = Body()
        # Paint does not chip along the ribs: they are pressed, not cut. Their faces say so themselves, and so do the edges of the sheet there.
        smooth, near = door.mesh.faces.layers.int.new("fr_ring"), door.mesh.verts.layers.float.new("fr_near")
        door.rings([pan(.0030 * (1. - math.sin(a)), .0840 - .0030 * (1. - math.cos(a))) for a in (math.pi / 2. * k / steps for k in range(steps + 1))] + [pan(0., .0690), pan(.0010, .0682), pan(.0080, .0682)])
        # The ribs are pressed into the same sheet.
        ribs = [(-H / 2. + .070 + k * .012) for k in range(3)]
        holes, before = [], set(door.mesh.faces)
        if lv < 2:
            for v in ribs:
                shape = lambda d, v=v: rounded(W - .080 + 2. * d, .0052 + 2. * d, .0026 + d, (4, 2)[lv], (0., v))
                door.rings([[front(p, q, .0840 + o) for p, q in shape(-d)] for d, o in ((.0016, .0016), (.0008, .0013), (.0002, .0005), (0., 0.))[:: (1, 3)[lv]]])
                door.fill(shape(-.0016), [], front, .0840 + .0016)
                holes.append(shape)
            for face in door.mesh.faces:
                if face not in before: face[smooth] = 2
        door.fill(lambda d: rounded(W - .004 - 2. * (.0030 + d), H - .004 - 2. * (.0030 + d), max(.0030 - d, .0006), n), holes, front, .0840)
        for v in door.mesh.verts:
            if holes and ribs[0] - .0060 < v.co.z - Z < ribs[-1] + .0060 and abs(v.co.x) < W / 2. - .0300: v[near] = 1.
        door.made(kit, "door (shut)", putty, lods)
        # Blender's x is Unity's the other way round: the hinge is on the left, the lock on the right.
        hx, hy = -W / 2. + .0010, -.0700
        if lv < 2:
            count, r, m = (12, 6)[lv], .0034, (10, 6)[lv]
            long = (H - .024) / count
            for k in range(count): bar(kit, "hinge knuckle", chrome, [[(hx + u, hy + v, Z - H / 2. + .012 + k * long + z) for u, v in s.circle(r, m)] for z in (.0004, long - .0004)], lods, wear=False)
            if lv == 0:
                rod(kit, "hinge pin", chrome, (hx, hy, Z - H / 2. + .0100), (hx, hy, Z + H / 2. - .0100), .0016, 6, lods)
        else: bar(kit, "hinge", chrome, [[(hx + u, hy + v, z) for u, v in s.circle(.0032, 6)] for z in (Z - H / 2. + .012, Z + H / 2. - .012)], lods, wear=False)
        lx, face = W / 2. - .032, s.front(-.0840, 0., Z)
        if lv < 2:
            plate = lambda inset: rounded(.0300 - 2. * inset, .0380 - 2. * inset, .0040 - inset, (3, 1)[lv], (lx, .030))
            Body().rings(s.bevel(face, plate, .0006, 1, .0010) + [[face(u, v, 0.) for u, v in plate(0.)]]).fill(plate(.0006), [], face, .0010).made(kit, "lock plate", chrome, lods, wear=False)
            lock(kit, lods, lv, lambda u, v, w=0.: face(u, v, w + .0010), (lx, .030), .0098, .0042)
        # A lip for the fingers, bent from a strip and spot-welded on.
        lip = [(0., -.0030), (.0012, -.0030), (.0012, -.0008), (.0060, -.0006), (.0086, .0004), (.0098, .0024), (.0098, .0036), (.0086, .0036), (.0080, .0020), (.0060, .0012), (.0008, .0010), (0., .0006)] if lv == 0 else [(0., -.0030), (.0090, -.0006), (.0096, .0034), (0., .0010)]
        bar(kit, "pull lip", putty, [[face(lx + u, -.012 + v, w) for w, v in lip] for u in (-.0250, .0250)], lods, TOUCHED)
        ly, lw, lh = .1200, .20, .07
        ring = lambda a, b, r, out: [face(u, v, out) for u, v in rounded(a, b, r, (2, 1, 1)[lv], (0., ly))]
        Body().rings([ring(lw - .0010, lh - .0010, .0008, .0004), ring(lw - .0006, lh - .0006, .0010, .0018), ring(lw + .0004, lh + .0004, .0012, .0024), ring(lw + .0072, lh + .0072, .0020, .0024), ring(lw + .0080, lh + .0080, .0022, .0016), ring(lw + .0080, lh + .0080, .0022, 0.)][:: (1, 2, 2)[lv]]).made(kit, "label holder", chrome, lods, wear=False)
        if lv == 0:
            for u in (-1., 1.):
                at = (u * (lw / 2. + .0022), ly)
                Body().rings([[face(p, q, w) for p, q in s.circle(r, 8, at)] for r, w in ((.0005, .0032), (.0013, .0030), (.0016, .0023))]).fill(s.circle(.0005, 8, at), [], face, .0032).made(kit, "holder rivet", chrome, lods, wear=False)
    s.fits(kit, data)


def build_RegisterBook(kit):
    """A ledger that lies open: boards in cloth with leather corners, two blocks of leaves that fan out a little, a ribbon, a pen on a chain."""
    data = start(kit, "Kit_RegisterBook")
    printed(kit, "register_book", ("page",), "012")
    import _station_common as sc
    vinyl, black, chrome = "Prop_Vinyl", worn("Prop_PlasticBlack"), "Prop_Chrome"
    CW, CD, CT, BLOCK, PW, PD = .43, .30, .004, .012, .205, .285
    top = s.top(0.)
    for lv in (0, 1, 2):
        lods = str(lv)
        for sx in (-1., 1.):
            at = (sx * (CW / 4. + .0035), 0.)
            shape = lambda inset: rounded(CW / 2. - .0075 - 2. * inset, CD - 2. * inset, .0030 - min(inset, .0024), (2, 1, 1)[lv], at)
            body = Body().rings(s.bevel(top, shape, .0012, (2, 1, 1)[lv], CT) + [[top(u, v, .0010) for u, v in shape(0.)], [top(u, v, 0.) for u, v in shape(.0010)]], close=True)
            body.fill(shape(.0012), [], top, CT)
            body.made(kit, "board", vinyl, lods, wear=False)
            if lv == 0:
                # Leather over the two outer corners.
                for sy in (-1., 1.):
                    x, y = sx * CW / 2., sy * CD / 2.
                    bar(kit, "board corner", vinyl, [[(x + sx * .0003 - sx * u, y + sy * .0003 - sy * v, z) for u, v in ((.0024, 0.), (.0330, 0.), (.0300, .0040), (.0040, .0300), (0., .0330), (0., .0024))] for z in (-.0000, CT + .0005)], lods, wear=False)
        # The back is a strip of the same cloth; over it the two blocks are sewn together, and their leaves go down into the gutter.
        bar(kit, "spine", vinyl, [[(x, y, z) for x, z in ((.0098, 0.), (.0105, .0016), (.0080, .0034), (-.0080, .0034), (-.0105, .0016), (-.0098, 0.))] for y in (-CD / 2. + .0004, CD / 2. - .0004)], lods, wear=False)
        blank(kit, "gutter", [[(sx * .0044, y0, CT + .0006), (sx * .0044, y1, CT + .0006), (0., y1, CT - .0004), (0., y0, CT - .0004)][::int(sx)] for sx in (-1., 1.) for y0, y1 in ((-PD / 2., PD / 2.),)], lods)
        for sx in (-1., 1.):
            # The leaves lie in the curve of the page above them; towards the edge they slid apart in a few gatherings.
            count = (5, 2, 1)[lv]
            curve_ = lambda t: .0003 + (BLOCK - .0011) * (1. - math.exp(-t * 9.))
            stations = [k / (10, 6, 3)[lv] for k in range((10, 6, 3)[lv] + 1)]
            pieces = []
            for sy in (-1., 1.):
                y = sy * (PD / 2. - .0016)
                for t0, t1 in zip(stations, stations[1:]):
                    a, b = .004 + t0 * (PW - .0035), .004 + t1 * (PW - .0035)
                    pieces.append(([(sx * a, y, CT), (sx * b, y, CT), (sx * b, y, CT + curve_(t1)), (sx * a, y, CT + curve_(t0))], (0., sy, 0.)))
            dice, high, out = random.Random(f"leaves {sx}"), curve_(1.), .004 + PW - .0035
            edges = [(k / count, dice.uniform(-.0012, .0003)) for k in range(count)]
            for k, (share, slide) in enumerate(edges):
                z0, z1 = CT + high * share, CT + high * (share + 1. / count)
                x = sx * (out + slide + .0012 * (1. - share))
                pieces.append(([(x, -PD / 2. + .0016, z0), (x, PD / 2. - .0016, z0), (x, PD / 2. - .0016, z1), (x, -PD / 2. + .0016, z1)], (sx, 0., 0.)))
            sides(kit, "page block", pieces, lods, number=own("register leaves", sx > 0.))
        if lv < 2:
            for sy in (-1., 1.): rod(kit, "headband", vinyl, (-.0060, sy * (PD / 2. + .0004), CT + .0040), (.0060, sy * (PD / 2. + .0004), CT + .0040), .0022, 6, lods)
        if lv == 0:
            # A ribbon in the gutter that comes out below.
            ribbon = Body()
            line = [(.0012, PD / 2. - .01, .0100), (.0006, .04, .0062), (.0010, -.08, .0062), (.0016, -PD / 2. + .004, .0070), (.0030, -PD / 2. - .0012, .0062), (.0046, -PD / 2. - .0040, .0052)]
            for (xa, ya, za), (xb, yb, zb) in zip(line, line[1:]):
                # Its reverse lies a hair lower: what shares all its corners would be made one face.
                for way, z in ((-1, 0.), (1, -.00012)): ribbon.mesh.faces.new([ribbon.mesh.verts.new(p) for p in ((xa - .0026, ya, za + z), (xa + .0026, ya, za + z), (xb + .0026, yb, zb + z), (xb - .0026, yb, zb + z))][::way])
            ribbon.made(kit, "ribbon", vinyl, lods, wear=False)
        # The pen in front of its stand. Unity's places; x turned round.
        bx, by = CW / 2. + .045, -.06
        n = (24, 12, 8)[lv]
        ring = lambda r, z: [(bx + u, by + v, z) for u, v in s.circle(r, n)]
        foot = [ring(.0040, .0170), ring(.0052, .0166), ring(.0060, .0150), ring(.0125, .0135), ring(.0186, .0112), ring(.0212, .0080), ring(.0220, .0050), ring(.0220, .0016), ring(.0212, 0.)][:: (1, 2, 4)[lv]]
        Body().rings(foot).fill([(bx + u, by + v) for u, v in s.circle(.0040, n)], [], top, .0170).made(kit, "pen base", black, lods, wear=False)
        pen0, pen1 = Vector((CW / 4. + .02, -.02, CT + BLOCK + .0040)), Vector((CW / 4. + .15, -.05, CT + BLOCK + .0040))
        way = (pen1 - pen0).normalized()
        stations = ((-.0080, .0005), (-.0050, .0008), (-.0046, .0016), (.0010, .0026), (.0100, .0036), (.0110, .0040), (.0560, .0042), (.0565, .0045), (.1180, .0045), (.1240, .0042), (.1310, .0034), (.1330, .0015)) if lv == 0 else ((-.0080, .0006), (.0100, .0036), (.1240, .0044), (.1330, .0020)) if lv == 1 else ((-.0080, .0008), (.1330, .0042))
        sides_ = (12, 6, 4)[lv]
        side, up = way.cross(Vector((0., 0., 1.))).normalized(), None
        up = side.cross(way)
        tube = [[pen0 + way * d + r * (math.cos(a) * side + math.sin(a) * up) for a in (2. * math.pi * k / sides_ for k in range(sides_))] for d, r in stations]
        if lv == 0:
            bar(kit, "pen tip", chrome, tube[:3], lods, wear=False)
            bar(kit, "pen barrel", black, tube[2:], lods, TOUCHED, wear=False)
            clip = [(.1270, .0036), (.1265, .0068), (.1180, .0070), (.0900, .0060), (.0880, .0052), (.0876, .0060), (.0900, .0068), (.1185, .0078), (.1278, .0076), (.1282, .0036)]
            bar(kit, "pen clip", chrome, [[pen0 + way * d + up * r + side * u for d, r in clip] for u in (-.0014, .0014)], lods, wear=False)
        else: bar(kit, "pen barrel", black, tube, lods, wear=False)
        # The chain: from the pen's end over the stand, a slack loop on the counter in front of it, and back up to its top.
        lies = [pen0 + way * .1325] + [Vector(p) for p in ((.2500, -.0420, .0140), (.2390, -.0340, .0026), (.2290, -.0480, .0014), (.2300, -.0800, .0014), (.2450, -.1050, .0014), (.2690, -.1120, .0014), (.2790, -.0970, .0014), (.2800, -.0790, .0026), (.2740, -.0690, .0135), (bx, by, .0176))]
        if lv == 0:
            beads, line, due = Body(), s.curve(lies, 8), .0036
            for p, q in zip(line, line[1:]):
                long = (q - p).length
                while due < long:
                    at, r = p.lerp(q, due / long), .0012
                    ball = [[at + Vector((r * math.sin(f) * math.cos(g), r * math.sin(f) * math.sin(g), r * math.cos(f))) for g in (2. * math.pi * j / 5. for j in range(5))] for f in (.80, 2.34)]
                    beads.rings(ball, close=True)
                    beads.mesh.faces.new([beads.mesh.verts.new(c) for c in ball[0]])
                    due += .0036
                due -= long
            beads.made(kit, "bead", chrome, lods, wear=False)
            s.cable(kit, "bead wire", chrome, s.curve(lies, 2), .0004, 3, lods)
        elif lv == 1: s.cable(kit, "chain", chrome, s.curve(lies, 2), .0009, 3, lods)
    s.fits(kit, data)


def build_SecurityLetters(kit):
    """Unity's letters, to the last point of their outline (they were delivered once and are not drawn again): sawn from plate, the
    edges broken with a file, each on studs with a nut behind it."""
    data = start(kit, "Kit_SecurityLetters")
    metal = "Prop_Aluminium"
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(s.library() / "Assets/Resources/Props/Models/Kit_SecurityLetters.fbx"))
    new = [o for o in bpy.data.objects if o not in before]
    source = max((o for o in new if o.type == "MESH"), key=lambda o: len(o.data.polygons))
    bpy.context.view_layer.update()
    points = [source.matrix_world @ v.co for v in source.data.vertices]
    low = [min(p[i] for p in points) for i in range(3)]
    high = [max(p[i] for p in points) for i in range(3)]
    want_low, want_high = (-data["boundsMax"][0], -data["boundsMax"][2], data["boundsMin"][1]), (-data["boundsMin"][0], -data["boundsMin"][2], data["boundsMax"][1])
    # The studs are another piece there; the plates must lie where they lay.
    if any(abs(a - b) > 5e-4 for a, b in zip(low + [high[0], high[2]], want_low + (want_high[0], want_high[2]))): raise SystemExit(f"{kit.name}: Unity's letters lie at {low} {high}, not at {want_low} {want_high}")
    face_y, mesh = low[1], bmesh.new()
    mesh.from_mesh(source.data)
    mesh.transform(source.matrix_world)
    bmesh.ops.remove_doubles(mesh, verts=mesh.verts, dist=2e-6)
    flat = [f for f in mesh.faces if all(abs(v.co.y - face_y) < 2e-5 for v in f.verts)]
    border = {}
    inside = set(flat)
    for f in flat:
        for loop in f.loops:
            if sum(g in inside for g in loop.edge.link_faces) == 1: border[loop.vert] = loop.link_loop_next.vert
    outlines = []
    while border:
        first, line = next(iter(border)), []
        at = first
        while at in border:
            line.append((at.co.x, at.co.z))
            at = border.pop(at)
        outlines.append(line)
    mesh.free()
    for o in new: bpy.data.objects.remove(o)
    area = lambda line: sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(line, line[1:] + line[:1])) / 2.
    thick, front = .00635, s.front(face_y)

    def inset(line, d):
        """The same outline, d metres into the letter; the outer lines run against the clock and the holes with it."""
        out = []
        for a, b, c in zip(line[-1:] + line[:-1], line, line[1:] + line[:1]):
            e, f = Vector((b[0] - a[0], b[1] - a[1])), Vector((c[0] - b[0], c[1] - b[1]))
            if e.length < 1e-9 or f.length < 1e-9: out.append(b); continue
            e.normalize(); f.normalize()
            m, n = Vector((-e.y, e.x)), Vector((-f.y, f.x))
            k = (m + n)
            k = k / max(k.dot(m), .35) if k.length > 1e-6 else m
            out.append((b[0] + k.x * d, b[1] + k.y * d))
        return out

    if sum(area(line) for line in outlines) < 0.: outlines = [line[::-1] for line in outlines]
    for lv in (0, 1, 2):
        lods = str(lv)
        few = [line if lv == 0 else simpler(line, (.00006, .00022)[lv - 1]) for line in outlines]
        walls = Body()
        for line in few:
            rows = [[front(u, v, -out) for u, v in inset(line, d)] for d, out in ((.0005, 0.), (0., .0005), (0., thick - .0003), (.0003, thick))] if lv == 0 else [[front(u, v, -out) for u, v in line] for out in (0., thick)]
            walls.rings(rows)
        edge = .0005 if lv == 0 else 0.
        sheet = plates([inset(line, edge) for line in few], front)
        for tri in sheet: walls.mesh.faces.new([walls.mesh.verts.new(p) for p in tri])
        walls.made(kit, "letters", metal, lods, wear=False)
        if lv == 2: continue
        # Two studs behind each letter, where there is metal to hold them.
        for x, z in studs(outlines):
                n = (8, 5)[lv]
                bar(kit, "stud", metal, [[(x + u, y, z + v) for u, v in s.circle(.0016, n)] for y in (face_y + thick - .0002, 0.)], lods, wear=False)
                if lv == 0: bar(kit, "stud nut", metal, [[(x + u, y, z + v) for u, v in s.circle(.0042, 6)] for y in (-.0030, -.0002)], lods, wear=False)
    s.fits(kit, data)


def studs(outlines):
    """For every letter the place farthest from its edges, once above and once below."""
    def near(p, line):
        best, inside = 1., False
        for a, b in zip(line, line[1:] + line[:1]):
            dx, dy = b[0] - a[0], b[1] - a[1]
            t = max(0., min(1., ((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / max(dx * dx + dy * dy, 1e-12)))
            best = min(best, math.hypot(p[0] - a[0] - t * dx, p[1] - a[1] - t * dy))
            if (a[1] > p[1]) != (b[1] > p[1]) and p[0] < a[0] + (p[1] - a[1]) * dx / dy: inside = not inside
        return best, inside

    out, area = [], lambda line: sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(line, line[1:] + line[:1]))
    holes = [line for line in outlines if area(line) < 0.]
    for line in (line for line in outlines if area(line) > 0.):
        xs = [p[0] for p in line]
        low, high = min(xs), max(xs)
        for z0, z1 in ((.014, .034), (.070, .090)):
            best = (0., None)
            for i in range(1, 28):
                for j in range(5):
                    p = (low + (high - low) * i / 28., z0 + (z1 - z0) * j / 4.)
                    room, inside = near(p, line)
                    for hole in holes:
                        d, within = near(p, hole)
                        room, inside = min(room, d), inside and not within
                    if inside and room > best[0]: best = (room, p)
            if best[1]: out.append(best[1])
    return out


def simpler(line, slack):
    """Fewer points for the same curve."""
    out = list(line)
    k, tries = 0, 0
    while len(out) > 6 and tries < len(out):
        a, b, c = out[k - 1], out[k], out[(k + 1) % len(out)]
        dx, dy = c[0] - a[0], c[1] - a[1]
        off = abs((b[0] - a[0]) * dy - (b[1] - a[1]) * dx) / max(math.hypot(dx, dy), 1e-9)
        if off < slack and math.hypot(dx, dy) < .02:
            out.pop(k)
            tries = 0
            k %= len(out)
        else:
            k, tries = (k + 1) % len(out), tries + 1
    return out


def plates(outlines, plane):
    """The faces of several letters, holes and all, as triangles."""
    curve = bpy.data.curves.new("letters", "CURVE")
    curve.dimensions, curve.fill_mode = "2D", "BOTH"
    for points in outlines:
        line = curve.splines.new("POLY")
        line.points.add(len(points) - 1)
        for point, (u, v) in zip(line.points, points): point.co = (u, v, 0., 1.)
        line.use_cyclic_u = True
    holder = bpy.data.objects.new("letters", curve)
    bpy.context.scene.collection.objects.link(holder)
    bpy.context.view_layer.update()
    flat = bpy.data.meshes.new_from_object(holder.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bpy.data.objects.remove(holder)
    ahead, out = plane(0., 0., 1.) - plane(0., 0., 0.), []
    for polygon in flat.polygons:
        points = [plane(flat.vertices[k].co.x, flat.vertices[k].co.y, 0.) for k in polygon.vertices]
        if (points[1] - points[0]).cross(points[2] - points[0]).dot(ahead) < 0.: points = points[::-1]
        out.append(points)
    bpy.data.meshes.remove(flat)
    return out
