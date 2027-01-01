"""The furniture of a house that stands heaped in the yellow hall, for the Unreal build only: a dining hutch, a curio cabinet, a bookcase, a
credenza, a chest of drawers, a night stand. American middle-priced goods of 1965 to 1985, put together as such things were: a face frame in
front of the boards, doors of stiles, rails and a raised panel, lipped drawers, mitred mouldings, a bracket base on glue blocks, a back of
hardboard in a rabbet with a row of staples. In the heaps one sees them from behind and from below, so those sides are made too.

Unity's sizes, collision, stands and heaps stay (Tools/Blender/frontrooms_kit/assets/{hutch,display_cabinet,bookcase,credenza,dresser_70s,
nightstand2}.py). What was looked up is in the job's research.md.
"""
import math
import random

from mathutils import Matrix, Vector

import kitlib
import unreal_shapes as s
from unreal_shapes import Body, cable, rounded, tell
from unreal_home_wood import (BRASS, HARDBOARD, LEVELS, STEEL, along, around, bail, board, door, dots, edge, fibre, grain, hinge, keyhole, knob, moulding, plate, poly, rect, screw,
                              slab, standing, staples, sticker, swept, timber, turned)
from unreal_wear import TOUCHED, own, use, worn

MODELS = {"hutch": ("Kit_Hutch", "A"), "display_cabinet": ("Kit_DisplayCabinet", "A"), "bookcase": ("Kit_Bookcase", "A"), "credenza": ("Kit_Credenza", "AB"), "dresser_70s": ("Kit_Dresser70s", "A"),
          "nightstand2": ("Kit_Nightstand2", "AB"), "side_table_turned": ("Kit_SideTableTurned", "A"), "dresser_low": ("Kit_DresserLow", "A"), "credenza_laminate": ("Kit_Credenza_Laminate", "A")}
SMOOTH_ANGLE = 32.
VARIANTS = {"Kit_Hutch": {"Kit_Hutch_Cherry": {"Prop_WoodEbony_Worn": "Prop_WoodCherry_Worn"}}}
GLASS, FLAKE = "Prop_Glass", "Prop_Chipboard"
worn("Prop_WoodCherry")
kitlib.register_slot(GLASS, (.10, .11, .10), .08)
kitlib.register_slot(FLAKE, (.34, .25, .15), .85)
BACKWARDS = Matrix(((-1., 0., 0., 0.), (0., 0., 1., 0.), (0., 1., 0., 0.), (0., 0., 0., 1.)))       # right, up, out as one looks at the back
# Edges: (how far in, below the face).
OGEE = [(.0115, 0.), (.0098, -.0003), (.0090, -.0020), (.0087, -.0036), (.0062, -.0046), (.0038, -.0070), (.0024, -.0104), (.0018, -.0138), (.0005, -.0156), (0., -.0182), (0., -.0228), (.0008, -.0242), (.0022, -.0250)]
THUMB = [(.0130, 0.), (.0112, -.0004), (.0104, -.0022), (.0078, -.0034), (.0046, -.0058), (.0018, -.0092), (.0004, -.0132), (0., -.0165), (.0004, -.0195), (.0022, -.0222), (.0042, -.0230)]
NOSE = [(.0110, 0.), (.0068, -.0009), (.0032, -.0036), (.0008, -.0078), (0., -.0125), (.0008, -.0172), (.0032, -.0214), (.0068, -.0241), (.0110, -.0250)]
LIPPED = [(.0125, 0.), (.0094, -.0003), (.0086, -.0019), (.0064, -.0025), (.0038, -.0042), (.0014, -.0068), (.0002, -.0096), (0., -.0112)]


def thinner(profile, thick, lv=0):
    """A profile for a board of another thickness; far away with every third point."""
    k = thick / -profile[-1][1]
    line = [(i, o * k) for i, o in profile]
    return line if lv == 0 else [line[0]] + line[2:-1:3] + [line[-1]]


def begin(kit, base):
    use(kit)
    grain(kit)
    return s.dress(kit, base)


def end(kit, data, stands=False):
    if stands:
        for part in kit.parts: part["fr_stands"] = True
    s.fits(kit, data)


def bracket(u0, u1, foot, rise, high, steps, both=True):
    """The board of a bracket base: two feet, and between them the cut that a band saw made in one sweep."""
    sweep = lambda t: (.050 * t, rise * (1. - (1. - t) ** 1.7 if t > .45 else .78 * t * (1.45 - t)))
    curve = [sweep(k / steps) for k in range(steps + 1)]
    top = curve[-1][1]
    curve = [(x, y * rise / max(top, 1e-6)) for x, y in curve]
    out = [(u0, 0.), (u0 + foot, 0.)] + [(u0 + foot + x, y) for x, y in curve[1:]]
    if both: out += [(u1 - foot - x, y) for x, y in curve[:0:-1]] + [(u1 - foot, 0.), (u1, 0.)]
    else: out += [(u1, rise)]
    return out + [(u1, high), (u0, high)]


def mirrored(points): return [(-u, v) for u, v in reversed(points)]


def base(kit, slot, cx, y0, y1, out, lv, lods, high=.068, cap=.100, foot=.115, rise=.034, tree="base"):
    """The bracket base round three sides, its cap moulding, glue blocks in the corners. y0: the face line above it."""
    steps, line = (7, 3)[lv], edge(.019, .0016, (2, 1)[lv])
    y1 -= .0016                                         # the board of the side ends behind it
    plate(kit, "base front", slot, bracket(-cx - out, cx + out, foot, rise, high, steps), s.front(y0 - out), line, lv, lods, grown=(1., 0.), tree=tree)
    side = bracket(y0 - out + .019, y1, foot - .019, rise, high, steps)
    plate(kit, "base side", slot, side, s.right(cx + out), line, lv, lods, grown=(1., 0.), tree=tree + "r")
    plate(kit, "base side", slot, mirrored(side), s.left(-cx - out), line, lv, lods, grown=(1., 0.), tree=tree + "l")
    k = out / .0165
    # A hair proud of the board below it, and its back behind the face above: no two faces in one plane.
    shape = [(-.014, high - .003), (out + .0012, high - .003), (out + .0012, high + .0010), (.0152 * k, high + .0034), (.0126 * k, high + .0052), (.0100 * k, high + .0062), (.0088 * k, high + .0100), (.0080 * k, high + .0150),
             (.0062 * k, high + .0200), (.0034 * k, high + .0245), (.0014 * k, high + .0268), (.0012 * k, high + .0292), (-.0008, high + .0298), (-.0008, cap), (-.014, cap)]
    if lv: shape = shape[:3] + shape[4:11:3] + shape[12:]
    swept(kit, "base moulding", slot, [(-cx, y1 - .0008), (-cx, y0), (cx, y0), (cx, y1 - .0008)], shape, s.top(0.), lv, lods, closed=False, tree=tree)
    for sx in (-1, 1):
        for y, sy in ((y0 + .019 - out, 1.), (y1 - .0270, -1.)):        # the rear ones sit inside the back rail
            x = sx * (cx + out - .019)
            pts = [(x, y), (x - sx * .042, y), (x, y + sy * .042)]
            if sx * sy > 0.: pts = pts[::-1]
            plate(kit, "glue block", "Prop_PinePallet", poly(pts), s.top(high - .004), [(.0006, 0.), (0., -.0006), (0., -high + .012)], lv, lods, wear=False, tree=f"{sx}{sy}")


def crown(kit, slot, cx, y0, y1, z0, shape, lv, lods, tree="crown"):
    y1 -= .0016
    swept(kit, "crown", slot, [(-cx, y1), (-cx, y0), (cx, y0), (cx, y1)], [(p, z0 + q) for p, q in shape], s.top(0.), lv, lods, closed=False, tree=tree)


def dentils(kit, slot, cx, y0, y1, z, lods, wide=.0100, gap=.0075, high=.0125, deep=.0055):
    """A row of small blocks under the crown, round three sides."""
    import bmesh
    mesh = bmesh.new()
    for plane, u0, u1 in ((s.front(y0), -cx, cx), (s.right(cx), y0, y1), (s.left(-cx), -y1, -y0)):
        n = int((u1 - u0 - wide) / (wide + gap))
        step = (u1 - u0 - wide) / n
        for k in range(n + 1):
            u = u0 + step * k
            a = [mesh.verts.new(plane(p, q, 0.)) for p, q in rect(u, z, u + wide, z + high)]
            b = [mesh.verts.new(plane(p, q, deep)) for p, q in rect(u + .0005, z + .0005, u + wide - .0005, z + high - .0005)]
            for i in range(4): mesh.faces.new((a[i], a[(i + 1) % 4], b[(i + 1) % 4], b[i]))
            mesh.faces.new(b)
    obj = tell(kit._new_object("dentils", mesh, timber(slot), "metres", "xz"), lods)
    return along(kit, obj, (0., 0., 1.), (1., 0., 0.))


def lipped(kit, slot, plane, at, size, lv, lods, tree, out=.0112, kind=None, turn=0.):
    """A drawer front whose edge laps over the frame."""
    w, h = size
    c, n = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    place = lambda u, v, o=0.: plane(at[0] + u * c - v * n, at[1] + u * n + v * c, o)
    line = thinner(LIPPED, .0112, lv)
    plate(kit, "drawer front", slot, lambda d: rounded(w - 2. * d, h - 2. * d, .0012, 1), place, line, lv, lods, grown=(1., 0.), tree=tree, back=False, out=out, kind=kind)
    return place


def routed(kit, name, slot, plane, at, size, lv, lods, tree, thick=.022, border=.042, grown=(1., 0.), turn=0.):
    """A slab front with a groove that a router ran round it."""
    w, h = size
    c, n = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    place = lambda u, v, o=0.: plane(at[0] + u * c - v * n, at[1] + u * n + v * c, o)
    body, e = Body(), .0036
    outer = lambda d: rounded(w - 2. * d, h - 2. * d, max(.0020 - d, 2e-5), 1)
    steps = (4, 1)[lv]
    body.rings([[place(u, v, thick - e * (1. - math.cos(a))) for u, v in outer(e * (1. - math.sin(a)))] for a in (math.pi / 2. * k / steps for k in range(steps + 1))] + [[place(u, v, 0.) for u, v in outer(0.)]])
    inner = lambda d: rounded(w - 2. * (border + d), h - 2. * (border + d), max(.0075 - d, .0006), (4, 1)[lv])
    hole = lambda d: inner(-d)
    body.fill(lambda d: outer(e + d), [hole], place, thick)
    groove = ((0., 0.), (.0007, -.0014), (.0019, -.0027), (.0033, -.0031), (.0047, -.0027), (.0059, -.0014), (.0066, 0.)) if lv == 0 else ((0., 0.), (.0033, -.0029), (.0066, 0.))
    body.rings([[place(u, v, thick + o) for u, v in inner(i)] for i, o in groove], inward=True)
    body.fill(lambda d: inner(.0066 + d), [], place, thick)
    obj = body.made(kit, name, timber(slot), lods)
    obj["fr_tree"] = tree
    o = place(0., 0., 0.)
    along(kit, obj, place(*grown, 0.) - o, place(-grown[1], grown[0], 0.) - o)
    return place


def back(kit, x0, x1, z0, z1, y, lv, lods, dice, slot=HARDBOARD, scale=7., step=.115, thick=.0032, inset=.006):
    """The panel in the rabbet of the back, with its staples."""
    place = Matrix.Translation(((x0 + x1) / 2., y, (z0 + z1) / 2.)) @ BACKWARDS
    fibre(kit, "back panel", (x1 - x0, z1 - z0), place, thick, lv, lods, slot, scale)
    if lv == 0: staples(kit, lambda u, v, o=0.: place @ Vector((u, v, o)), around(-(x1 - x0) / 2., -(z1 - z0) / 2., (x1 - x0) / 2., (z1 - z0) / 2., step, dice, inset), lods)
    return lambda u, v, o=0.: place @ Vector((u, v, o))


# ------------------------------------------------------------ the dining hutch
def hutch(kit):
    """Two pieces, one on the other: a buffet with two lipped drawers over two raised panels, a glazed top with arched doors, a crown with dentils."""
    data, dice, W = begin(kit, "Kit_Hutch"), random.Random("hutch"), "Prop_WoodEbony"
    for lv, lods in LEVELS:
        more = dict(lv=lv, lods=lods)
        cx, face = .480, -.225
        front = s.front(face)
        for sx in (-1, 1): slab(kit, "side", W, (min(sx * .461, sx * cx), -.2065, .012), (max(sx * .461, sx * cx), .250, .776), "z", tree=f"b{sx}", **more)
        # The face frame, pinned and glued: two stiles, a middle one, rails between them.
        for sx in (-1, 1): slab(kit, "frame stile", W, (min(sx * .436, sx * cx), face, .070), (max(sx * .436, sx * cx), face + .019, .776), "z", tree=f"f{sx}", **more)
        for z0, z1 in ((.070, .126), (.606, .634), (.744, .776)): slab(kit, "frame rail", W, (-.436, face, z0), (.436, face + .019, z1), "x", ease=.0006, tree=f"r{z0}", wear=False, **more)
        for z0, z1 in ((.126, .606), (.634, .744)): slab(kit, "frame middle", W, (-.022, face, z0), (.022, face + .019, z1), "z", ease=.0006, tree=f"m{z0}", wear=False, **more)
        for sx in (-1, 1):
            x = sx * .2375
            at = lipped(kit, W, front, (x, .6900), (.449, .128), lv, lods, f"d{sx}", turn=.18 if sx > 0 else 0.)
            bail(kit, lambda u, v, o=0., at=at: at(u, v, .0112 + o), (0., .002), .076, lv, lods, style="bat")
            door(kit, f"p{sx}", W, front, (.449, .504), lv, lods, (x, .3660), .019, .0112, .058, rise=.046, lip=.0112)
            knob(kit, s.front(face - .0112), (sx * .0425, .5380), .0140, lv, lods)
            for z in (.190, .540): hinge(kit, front, (sx * .4660, z), .052, lv, lods, radius=.0034, leaf=.0105 if sx > 0 else 0., leaf2=.0105 if sx < 0 else 0.)
        plate(kit, "buffet top", W, lambda d: rounded(1. - 2. * d, .5 - 2. * d, .0030, (3, 1)[lv]), s.top(.800), thinner(OGEE, .025, lv), lv, lods, grown=(1., 0.), tree="top")
        base(kit, W, cx, -.235, .250, .0160, lv, lods)
        slab(kit, "bottom", W, (-.461, -.2065, .088), (.461, .2415, .107), "x", tree="bottom", **more)
        slab(kit, "back rail", W, (-.461, .2230, .030), (.461, .2415, .088), "x", tree="rail", **more)
        slab(kit, "buffet back", W, (-.463, .2420, .050), (.463, .2465, .775), "z", ease=.0004, tree="back", **more)
        behind = s.back(.2465)
        if lv == 0: staples(kit, behind, around(-.463, .050, .463, .775, .125, dice), lods)
        # The glazed top: its own sides and frame, a bead where it stands on the buffet.
        cu, yu = .460, -.060
        for sx in (-1, 1):
            slab(kit, "side", W, (min(sx * .441, sx * cu), yu + .0195, .800), (max(sx * .441, sx * cu), .250, 1.802), "z", tree=f"u{sx}", **more)
            slab(kit, "frame stile", W, (min(sx * .410, sx * cu), yu, .800), (max(sx * .410, sx * cu), yu + .0195, 1.802), "z", tree=f"v{sx}", **more)
        for z0, z1 in ((.800, .850), (1.700, 1.802)): slab(kit, "frame rail", W, (-.410, yu, z0), (.410, yu + .0195, z1), "x", ease=.0008, tree=f"u{z0}", **more)
        foot = [(-.008, .7985), (.0115, .7985), (.0115, .8035), (.0088, .8050), (.0048, .8082), (.0022, .8122), (.0016, .8150), (0., .8158), (-.008, .8158)]
        swept(kit, "foot bead", W, [(-cu, .2485), (-cu, yu), (cu, yu), (cu, .2485)], foot if lv == 0 else foot[:3] + foot[4:5] + foot[7:], s.top(0.), lv, lods, closed=False)
        for sx in (-1, 1):
            at = (sx * .20438, 1.2750)
            door(kit, f"g{sx}", W, s.front(yu), (.40625, .8450), lv, lods, at, .0190, -.0006, .045, rise=.085, spring=1.6975 - .045 - .115, lip=.0040, glass=GLASS, ogee=False)
            knob(kit, s.front(yu), (sx * .0237, 1.080), .0118, lv, lods)
            for z in (.970, 1.580): hinge(kit, s.front(yu), (sx * .4088, z), .050, lv, lods, radius=.0034)
        # Inside: boards with a groove between them, two shelves with a groove for plates, a ceiling.
        place = standing((0., .2465, 1.337))
        groove = [(x, (.0050, .0030, .0050)[k]) for g in [.0768 * j for j in range(5, -6, -1)] for k, x in enumerate((g + .0022, g, g - .0022))] if lv == 0 else []
        moulding(kit, "panelled back", W, [(-.443, 0.), (.443, 0.), (.443, .0050)] + groove + [(-.443, .0050)], 1.074, place, lv, lods, tree="panels")
        if lv == 0: staples(kit, behind, around(-.443, .802, .443, 1.872, .130, dice), lods)
        for z in (1.115, 1.405):
            line = [(.2400, z), (-.0265, z), (-.0285, z + .0020), (-.0285, z + .0110), (-.0270, z + .0150), (-.0230, z + .0178), (-.0190, z + .0190)]
            if lv == 0: line += [(.1900, z + .0190), (.1925, z + .0160), (.1960, z + .0160), (.1985, z + .0190)]
            moulding(kit, "plate shelf", W, line + [(.2400, z + .0190)], .882, Matrix.Identity(4), lv, lods, tree=f"s{z}")
        slab(kit, "ceiling", W, (-.441, yu + .0195, 1.700), (.441, .2410, 1.712), "x", tree="ceiling", **more)
        shape = [(-.014, -.002), (0., -.002), (.0024, .0006), (.0046, .0036), (.0054, .0072), (.0052, .0094), (.0068, .0104), (.0098, .0118), (.0122, .0152), (.0150, .0192), (.0192, .0232), (.0244, .0276), (.0294, .0332), (.0330, .0396),
                 (.0352, .0468), (.0362, .0542), (.0378, .0558), (.0398, .0574), (.0402, .0610), (.0402, .0782), (-.014, .0782)]
        crown(kit, W, cu, yu, .250, 1.800, shape if lv == 0 else shape[:2] + shape[4:18:4] + shape[18:], lv, lods)
        if lv == 0: dentils(kit, W, cu, yu, .250, 1.7830, lods)
        swept(kit, "frieze bead", W, [(-cu, .2485), (-cu, yu), (cu, yu), (cu, .2485)], [(-.004, 1.7690), (.0040, 1.7690), (.0062, 1.7708), (.0062, 1.7736), (.0040, 1.7754), (-.004, 1.7754)], s.top(0.), lv, lods, closed=False)
        plate(kit, "top", W, rect(-.500, -.1000, .500, .250), s.top(1.900), thinner(NOSE, .022, lv), lv, lods, grown=(1., 0.), tree="lid")
        for sx in (-1, 1):
            # Two plates of steel keep the top from tipping off.
            plane = s.back(.2502, -sx * 0., 0.)
            x = -sx * .4460
            plate(kit, "mending plate", "Prop_SteelBlack", lambda d, x=x: [(x + u, .8000 + v) for u, v in rounded(.026 - 2. * d, .112 - 2. * d, .0060, (4, 1)[lv])], plane, [(.0004, .0014), (0., .0010), (0., 0.)], lv, lods, back=False, wear=False)
            if lv == 0:
                for v in (-.046, -.030, .030, .046): screw(kit, plane, (x + (.004 if v in (-.030, .046) else -.004), .8000 + v), .0034, STEEL, 0, lods, dice.uniform(0., 180.), round_=False, cross=True, sunk=-.0015)
    end(kit, data, True)


def build_Hutch(kit): hutch(kit)


# ------------------------------------------------------------ the curio cabinet
def display(kit):
    """Oak and glass on three sides, glass shelves on brass strips, a lamp under the top, a crown."""
    data, dice, O = begin(kit, "Kit_DisplayCabinet"), random.Random("curio"), "Prop_WoodOak"
    cx, yf, yb = .415, -.165, .200
    for lv, lods in LEVELS:
        more = dict(lv=lv, lods=lods)
        base(kit, O, cx, yf, yb, .0195, lv, lods, high=.062, cap=.090, foot=.105, rise=.024)
        for sx in (-1, 1): slab(kit, "frame stile", O, (min(sx * .365, sx * cx), yf, .070), (max(sx * .365, sx * cx), yf + .0195, 1.722), "z", tree=f"f{sx}", **more)
        for z0, z1 in ((.070, .140), (1.620, 1.722)): slab(kit, "frame rail", O, (-.365, yf, z0), (.365, yf + .0195, z1), "x", ease=.0008, tree=f"r{z0}", **more)
        yc, zc = (yf + .0195 + yb) / 2., (.070 + 1.722) / 2.
        for sx, plane, at in ((1, s.right(cx), (yc, zc)), (-1, s.left(-cx), (-yc, zc))):
            door(kit, f"s{sx}", O, plane, (yb - yf - .0195, 1.722 - .070), lv, lods, at, .0195, 0., .046, top=.100, lip=0., glass=GLASS)
        for sx in (-1, 1):
            door(kit, f"d{sx}", O, s.front(yf), (.36125, 1.4750), lv, lods, (sx * .18188, .8800), .0190, -.0006, .045, lip=.0040, glass=GLASS, ogee=False)
            knob(kit, s.front(yf), (sx * .0238, .980), .0110, lv, lods)
            for z in (.300, 1.460): hinge(kit, s.front(yf), (sx * .3638, z), .050, lv, lods, radius=.0034)
        if lv == 0: keyhole(kit, s.front(yf), (.0238, .9200), lods, core=False)
        # Inside: a floor, a ceiling with the lamp, a back of oak veneer; outside it is hardboard.
        slab(kit, "floor", O, (-.3955, yf + .0195, .117), (.3955, .1940, .135), "x", tree="floor", **more)
        slab(kit, "ceiling", O, (-.3955, yf + .0195, 1.622), (.3955, .1940, 1.640), "x", tree="ceiling", **more)
        slab(kit, "back veneer", O, (-.3955, .1905, .070), (.3955, .1935, 1.776), "z", ease=.0002, tree="veneer", **more)
        behind = back(kit, -.408, .408, .030, 1.776, .1972, lv, lods, dice)
        sticker(kit, behind, (-.19, .470), (.105, .084), "maker", lv, lods, -2.5)
        turned(kit, "lamp", BRASS, [(.0360, 0.), (.0360, -.0100), (.0340, -.0120), (.0300, -.0120), (.0290, -.0070), (.0002, -.0060)][::-1] if lv == 0 else [(.0002, -.006), (.030, -.012), (.036, -.011), (.036, 0.)], Matrix.Translation((0., .030, 1.6220)), (24, 10)[lv], lods, wear=False, caps=(False, False))
        gap = (1.622 - .135) / 4.
        shelves = [.135 + gap * k for k in (1, 2, 3)]
        for z in shelves:
            obj = kit.box((.7840, .3060, .0064), (0., .0300, z), GLASS, bevel=.0009 if lv == 0 else 0., segments=1, name="glass shelf")
            tell(obj, lods, wear=False)
        for sx, plane in ((1, s.left(.3955)), (-1, s.right(-.3955))):
            for y in (-.108, .172):
                u = -y if sx > 0 else y
                plate(kit, "shelf strip", BRASS, rect(u - .0075, .150, u + .0075, 1.610), plane, [(.0008, .0026), (0., .0018), (0., 0.)], lv, lods, back=False, wear=False)
                if lv == 0:
                    dots(kit, "slots", worn("Prop_SteelBlack"), plane, [(u + d, .170 + .0254 * k) for k in range(56) for d in (-.0030, .0030)], .0014, lods, 4, .0027, 4.2)
                    for z in shelves:
                        clip = [(u - .0060, z - .0220), (u + .0060, z - .0220), (u + .0060, z - .0040), (u - .0060, z - .0040)]
                        plate(kit, "shelf clip", BRASS, clip, plane, [(.0010, .0120), (0., .0110), (0., .0020)], 1, lods, back=False, wear=False)
        shape = [(-.014, -.002), (0., -.002), (.0022, .0004), (.0042, .0030), (.0048, .0066), (.0046, .0086), (.0064, .0096), (.0088, .0120), (.0120, .0158), (.0164, .0194), (.0214, .0236), (.0258, .0290), (.0290, .0350), (.0308, .0414),
                 (.0312, .0452), (.0328, .0464), (.0330, .0490), (.0330, .0582), (-.014, .0582)]
        crown(kit, O, cx, yf, yb, 1.720, shape if lv == 0 else shape[:2] + shape[4:14:3] + shape[15:], lv, lods)
        plate(kit, "top", O, rect(-.450, -.200, .450, .200), s.top(1.800), thinner(NOSE, .022, lv), lv, lods, grown=(1., 0.), tree="lid")
    end(kit, data, True)


def build_DisplayCabinet(kit): display(kit)


# ------------------------------------------------------------ the bookcase
def bookcase(kit):
    """Sides that run to the floor, a shaped rail above and below, four shelves on pins that sag a little, a back of chipboard with nails."""
    data, dice, O = begin(kit, "Kit_Bookcase"), random.Random("bookcase"), "Prop_WoodOak"
    cx, xi, yf, yb, top = .432, .413, -.132, .150, 1.776
    for lv, lods in LEVELS:
        dice, more, n = random.Random("bookcase"), dict(lv=lv, lods=lods), (8, 3)[lv]
        feet = [(yf, 0.), (yf + .050, 0.)] + [((yf + yb) / 2. - .091 * math.cos(a), .050 * math.sin(a) ** .8) for a in (math.pi * k / n for k in range(1, n))] + [(yb - .050, 0.), (yb, 0.), (yb, top), (yf, top)]
        for plane, pts, key in ((s.right(cx), feet, "r"), (s.left(-cx), mirrored(feet), "l")): plate(kit, "side", O, pts, plane, edge(.019, .0022, (3, 1)[lv]), lv, lods, tree=key)
        arch = lambda z0, h, n=(12, 4)[lv]: [(-.340 + .680 * k / n, z0 + h * (1. - (2. * k / n - 1.) ** 2) ** .8) for k in range(n + 1)]
        plate(kit, "apron", O, [(-xi, .006), (-.362, .006)] + arch(.020, .032) + [(.362, .006), (xi, .006), (xi, .0750), (-xi, .0750)], s.front(yf + .0035), edge(.019, .0016, (2, 1)[lv]), lv, lods, grown=(1., 0.), tree="apron")
        plate(kit, "valance", O, [(-xi, top - .058), (-.362, top - .058)] + arch(top - .046, .030) + [(.362, top - .058), (xi, top - .058), (xi, top), (-xi, top)], s.front(yf + .0035), edge(.019, .0016, (2, 1)[lv]), lv, lods, grown=(1., 0.), tree="valance")
        slab(kit, "bottom shelf", O, (-xi, yf + .0005, .0750), (xi, .1440, .0940), "x", ease=.0024, tree="s0", **more)
        step = (top - .0940 - 4. * .019) / 5.
        z, levels = .0940, []
        for k in range(4):
            z += step
            levels.append(z)
            slab(kit, "shelf", O, (-xi + .0010, yf + .0100, z), (xi - .0010, .1420, z + .019), "x", ease=.0030, tree=f"s{k + 1}", bow=-dice.uniform(.0022, .0048), segments=(6, 2)[lv], **more)
            z += .019
        for sx, plane in ((1, s.left(xi)), (-1, s.right(-xi))):
            for y in (yf + .042, yb - .042):
                u = -y if sx > 0 else y
                if lv == 0: dots(kit, "pin holes", worn("Prop_SteelBlack"), plane, [(u, .190 + .032 * k) for k in range(48)], .0026, lods, 7)
                for zs in levels if lv == 0 else ():
                    x, yy, zz = plane(1., 0.) - plane(0., 0.), plane(0., 1.) - plane(0., 0.), plane(0., 0., 1.) - plane(0., 0., 0.)
                    turned(kit, "shelf pin", STEEL, [(.0036, .0006), (.0036, .0016), (.0024, .0018), (.0024, .0088), (.0016, .0094)], Matrix.Translation(plane(u, zs - .0030, 0.)) @ Matrix((x, yy, zz)).transposed().to_4x4(), 8, lods, wear=False, caps=(False, True))
        # A cove under the top, the top with a thumbnail edge.
        cove = [(-.004, top - .0200), (.0016, top - .0200), (.0022, top - .0174), (.0034, top - .0140), (.0060, top - .0098), (.0100, top - .0062), (.0142, top - .0044), (.0168, top - .0040), (.0168, top + .0004), (-.004, top + .0004)]
        swept(kit, "cove", O, [(-cx, yb - .0016), (-cx, yf), (cx, yf), (cx, yb - .0016)], cove if lv == 0 else cove[:2] + cove[4:5] + cove[7:], s.top(0.), lv, lods, closed=False)
        plate(kit, "top", O, rect(-.450, -.150, .450, .150), s.top(1.800), thinner(THUMB, .024, lv), lv, lods, grown=(1., 0.), tree="top")
        behind = back(kit, -xi - .007, xi + .007, .006, top, .1492, lv, lods, dice, FLAKE, 3.2, .150, .0050, .007)
        sticker(kit, behind, (.210, .620), (.105, .084), "maker", lv, lods, 1.8)
    end(kit, data, True)


def build_Bookcase(kit): bookcase(kit)


# ------------------------------------------------------------ the credenza of an executive's office
def credenza(kit, form):
    """Cherry veneer: a pedestal at either end with a small drawer over a file drawer, two doors between them, routed fronts, bails."""
    data, dice, C = begin(kit, "Kit_Credenza"), random.Random("credenza" + form), "Prop_WoodCherry"
    cx, yf, yb, z0, z1 = .740, -.188, .230, .070, .730
    front = s.front(yf)
    for lv, lods in LEVELS:
        more = dict(lv=lv, lods=lods)
        for sx in (-1, 1):
            slab(kit, "side", C, (min(sx * .721, sx * cx), yf - .0205, z0), (max(sx * .721, sx * cx), yb, z1), "z", tree=f"s{sx}", **more)
            slab(kit, "partition", C, (sx * .3405 - .0095, yf + .0018, z0 + .0012), (sx * .3405 + .0095, .2222, z1), "z", tree=f"p{sx}", **more)
            slab(kit, "drawer rail", C, (min(sx * .350, sx * .721), yf + .0010, .5380), (max(sx * .350, sx * .721), yf + .060, .5570), "x", tree=f"d{sx}", **more)
        slab(kit, "top rail", C, (-.721, yf + .0010, z1 - .019), (.721, yf + .060, z1), "x", tree="rail", **more)
        slab(kit, "bottom", C, (-.721, yf + .0010, z0), (.721, .2230, z0 + .019), "x", tree="bottom", **more)
        slab(kit, "door stop", C, (-.030, yf + .0018, z0 + .0012), (.030, yf + .020, z1), "z", tree="stop", **more)
        plate(kit, "top", C, lambda d: rounded(1.520 - 2. * d, .460 - 2. * d, .0040, (3, 1)[lv]), s.top(.760), thinner(OGEE, .030, lv), lv, lods, grown=(1., 0.), tree="top")
        for sx in (-1, 1):
            x0, x1 = sx * .3410, sx * .7180
            x, w = (x0 + x1) / 2., abs(x1 - x0)
            askew = form == "B" and sx > 0
            at = routed(kit, "box drawer", C, front, (x, .6435), (w, .165), lv, lods, f"v{sx}", turn=-.22 if askew else 0.)
            bail(kit, lambda u, v, o=0., at=at: at(u, v, .022 + o), (0., -.010), .076, lv, lods, style="bat")
            if lv == 0: keyhole(kit, lambda u, v, o=0., at=at: at(u, v, .022 + o), (0., .0520), lods)
            at = routed(kit, "file drawer", C, front, (x, .3170), (w, .4800), lv, lods, f"v{sx}")
            bail(kit, lambda u, v, o=0., at=at: at(u, v, .022 + o), (0., .1620), .076, lv, lods, style="bat", loose=askew)
            at = routed(kit, "door", C, front, (sx * .16950, .4000), (.3350, .6520), lv, lods, f"w{sx}", grown=(0., 1.))
            knob_at = (-sx * (.3350 / 2. - .0560), .1160)
            bail(kit, lambda u, v, o=0., at=at: at(u, v, .022 + o), knob_at, .076, lv, lods, style="bat", upright=True)
        # The plinth, set back for the feet.
        ky = yf - .0205 + .035
        slab(kit, "toe kick", C, (-.720, ky, 0.), (.720, ky + .018, z0), "x", tree="kick", **more)
        slab(kit, "rear plinth", C, (-.720, yb - .0200, 0.), (.720, yb - .0020, z0), "x", tree="rear", **more)
        for sx in (-1, 1):
            slab(kit, "plinth end", C, (min(sx * .702, sx * .720), ky + .018, 0.), (max(sx * .702, sx * .720), yb - .0200, z0), "y", tree=f"e{sx}", **more)
            for y, sy in ((ky + .018, 1.), (yb - .020, -1.)):
                pts = [(sx * .702, y), (sx * (.702 - .045), y), (sx * .702, y + sy * .045)]
                plate(kit, "glue block", "Prop_PinePallet", poly(pts[::-1] if sx * sy > 0. else pts), s.top(z0), [(0., 0.), (0., -.052)], lv, lods, wear=False, tree=f"{sx}{sy}")
        # Two sheets behind, met on the middle upright.
        slab(kit, "back upright", "Prop_PinePallet", (-.032, .2050, z0 + .019), (.032, .2240, z1), "z", tree="upright", **more)
        left = back(kit, -.727, -.0012, z0 + .004, z1, .2272, lv, lods, dice)
        back(kit, .0012, .727, z0 + .004, z1, .2272, lv, lods, dice)
        sticker(kit, left, (-.110, .150), (.105, .084), "maker", lv, lods, 2.2 if form == "A" else -3.)
    end(kit, data)


def build_Credenza(kit): credenza(kit, "A")
def build_Credenza__B(kit): credenza(kit, "B")


# ------------------------------------------------------------ the chest of drawers
def dresser(kit):
    """Teak veneer of the seventies: inset drawers between thin rails, oval plates, a plinth set back, chipboard and hardboard behind."""
    data, dice, K = begin(kit, "Kit_Dresser70s"), random.Random("dresser"), "Prop_WoodTeak"
    cx, xi, yf, yb, z0, z1 = .418, .400, -.217, .227, .075, 1.192
    front = s.front(yf)
    for lv, lods in LEVELS:
        more = dict(lv=lv, lods=lods)
        for sx in (-1, 1): slab(kit, "side", K, (min(sx * xi, sx * cx), yf, z0), (max(sx * xi, sx * cx), yb, z1), "z", ease=.0016, tree=f"s{sx}", **more)
        slab(kit, "bottom rail", K, (-xi, yf + .0006, z0), (xi, yf + .050, z0 + .020), "x", ease=.0008, tree="r0", **more)
        slab(kit, "top rail", K, (-xi, yf + .0006, z1 - .020), (xi, yf + .050, z1), "x", ease=.0008, tree="r9", **more)
        place = Matrix.Translation((0., .0300, z0 + .0095)) @ Matrix(((1., 0., 0., 0.), (0., -1., 0., 0.), (0., 0., -1., 0.), (0., 0., 0., 1.)))
        fibre(kit, "bottom", (2. * xi, .374), place, .0095, lv, lods, FLAKE, 3.2)
        plate(kit, "top", K, lambda d: rounded(.860 - 2. * d, .458 - 2. * d, .0060, (4, 1)[lv], (0., -.0010)), s.top(1.220), thinner(NOSE, .028, lv), lv, lods, grown=(1., 0.), tree="top")
        # Drawers, the grain of their fronts cut from one sheet of veneer.
        z, gap = z0 + .020, .0025
        for k, h in enumerate((.302, .277, .252, .178)):
            zc = z + gap + h / 2.
            fronts = ((0., 2. * xi - 2. * gap),) if k < 3 else ((-.2040, .3870), (.2040, .3870))
            for i, (x, w) in enumerate(fronts):
                sunk, turn = .0002 + .0014 * own("sunk", 4 * k + i), (0., .16, -.10, 0.)[k]
                c, n = math.cos(math.radians(turn)), math.sin(math.radians(turn))
                at = lambda u, v, o=0., x=x, zc=zc, sunk=sunk, c=c, n=n: front(x + u * c - v * n, zc + u * n + v * c, o - sunk)
                plate(kit, "drawer front", K, lambda d, w=w, h=h: rounded(w - 2. * d, h - 2. * d, .0012, 1), at, [(.0022, 0.), (.0007, -.0006), (0., -.0022), (0., -.0190)] if lv == 0 else [(.0012, 0.), (0., -.0012), (0., -.0190)], lv, lods, grown=(1., 0.), tree="veneer", back=False)
                for u in (-.205, .205) if k < 3 else (0.,): bail(kit, at, (u, .012 if k < 3 else .008), .076, lv, lods, style="oval", loose=k == 1 and u < 0.)
            z += h + 2. * gap
            if k < 3:
                slab(kit, "rail", K, (-xi, yf + .0006, z), (xi, yf + .050, z + .016), "x", ease=.0006, tree=f"r{k + 1}", **more)
                z += .016
            else: slab(kit, "drawer stile", K, (-.008, yf + .0006, z - h - 2. * gap), (.008, yf + .050, z), "z", ease=.0006, tree="stile", **more)
        # Behind the fronts it is dark: the drawers' own boxes.
        fibre(kit, "drawer boxes", (2. * xi, z1 - z0 - .02), Matrix.Translation((0., yf + .024, (z0 + z1) / 2.)) @ Matrix(((1., 0., 0., 0.), (0., 0., -1., 0.), (0., 1., 0., 0.), (0., 0., 0., 1.))), .003, lv, lods, HARDBOARD, 7.)
        # The plinth: a frame of boards on glue blocks.
        px, p0, p1 = .395, -.187, .215
        for y in (p0, p1 - .018): slab(kit, "plinth", K, (-px, y, 0.), (px, y + .018, z0), "x", tree=f"p{y}", **more)
        for sx in (-1, 1):
            slab(kit, "plinth end", K, (min(sx * (px - .018), sx * px), p0 + .018, 0.), (max(sx * (px - .018), sx * px), p1 - .018, z0), "y", tree=f"q{sx}", **more)
            for y, sy in ((p0 + .018, 1.), (p1 - .018, -1.)):
                pts = [(sx * (px - .018), y), (sx * (px - .063), y), (sx * (px - .018), y + sy * .045)]
                plate(kit, "glue block", "Prop_PinePallet", poly(pts[::-1] if sx * sy > 0. else pts), s.top(z0), [(0., 0.), (0., -.055)], lv, lods, wear=False, tree=f"{sx}{sy}")
        behind = back(kit, -cx + .007, cx - .007, z0 + .004, z1 - .0012, .2240, lv, lods, dice)
        sticker(kit, behind, (-.210, .330), (.110, .088), "maker", lv, lods, 1.4)
    end(kit, data, True)


def build_Dresser70s(kit): dresser(kit)


# ------------------------------------------------------------ the night stand
def nightstand(kit, form):
    """Colonial oak: two lipped drawers with a brass knob each, a bracket base, a top with a thumbnail edge."""
    data, dice, O = begin(kit, "Kit_Nightstand2"), random.Random("night" + form), "Prop_WoodOak"
    cx, face, yb, top = .236, -.1775, .197, .578
    front = s.front(face)
    for lv, lods in LEVELS:
        more = dict(lv=lv, lods=lods)
        for sx in (-1, 1):
            slab(kit, "side", O, (min(sx * .218, sx * cx), face + .019, .0315), (max(sx * .218, sx * cx), yb, top), "z", tree=f"s{sx}", **more)
            slab(kit, "frame stile", O, (min(sx * .200, sx * cx), face, .060), (max(sx * .200, sx * cx), face + .0185, top), "z", tree=f"f{sx}", **more)
        for z0, z1 in ((.060, .104), (.3440, .3660), (.5540, top)): slab(kit, "frame rail", O, (-.200, face, z0), (.200, face + .0185, z1), "x", ease=.0006, tree=f"r{z0}", wear=False, **more)
        for k, (z, h) in enumerate(((.2240, .2480), (.4595, .2010))):
            askew = form == "B" and k == 0
            at = lipped(kit, O, front, (0., z), (.4560, h), lv, lods, f"d{k}", turn=.30 if askew else 0.)
            knob(kit, lambda u, v, o=0., at=at: at(u, v, .0112 + o), (0., .004), .0148, lv, lods, missing=askew)
        base(kit, O, cx - .002, face - .0045, yb, .0068, lv, lods, high=.060, cap=.085, foot=.070, rise=.030)
        plate(kit, "top", O, rect(-.250, -.2000, .250, .2000), s.top(.600), thinner(THUMB, .022, lv), lv, lods, grown=(1., 0.), tree="top")
        slab(kit, "bottom", O, (-.218, face + .0185, .080), (.218, .1890, .096), "x", tree="bottom", **more)
        slab(kit, "back rail", O, (-.218, .1710, .020), (.218, .1890, .080), "x", tree="rail", **more)
        behind = back(kit, -.226, .226, .050, top, .1938, lv, lods, dice)
        if form == "A": sticker(kit, behind, (.080, .120), (.090, .072), "maker", lv, lods, -2.)
    end(kit, data)


def build_Nightstand2(kit): nightstand(kit, "A")
def build_Nightstand2__B(kit): nightstand(kit, "B")


# ------------------------------------------------------------ the turned side table
def side_table(kit):
    """Walnut stain: four legs turned into bobbins, square where the rails and the shelf go in, brass cups with a wheel, braces behind the rails."""
    data, dice, N = begin(kit, "Kit_SideTableTurned"), random.Random("side table"), "Prop_WoodWalnut"
    lx, block, high, rail, shelf = .182, .040, .638, .072, .185
    foot, mid0, mid1, head = .062, shelf - .034, shelf + .016, high - rail - .006
    for lv, lods in LEVELS:
        dice, more = random.Random("side table"), dict(lv=lv, lods=lods)
        sides = (16, 7)[lv]
        # The turning, from the cup up: a bulb, a long taper, a collar; then six bobbins with a fillet between them; a collar again.
        def bead(z0, z1, low, top, n): return [(low + (top - low) * math.sin(math.pi * k / n) ** .75, z0 + (z1 - z0) * (.5 - .5 * math.cos(math.pi * k / n))) for k in range(n + 1)]
        lower = [(.0150, .0480), (.0158, foot + .002)] + bead(foot + .003, foot + .021, .0128, .0192, (6, 3)[lv]) + [(.0112, foot + .0235), (.0112, foot + .026), (.0124, foot + .030), (.0166, mid0 - .012), (.0176, mid0 - .007), (.0158, mid0 - .004), (.0190, mid0 - .002), (.0190, mid0 + .004)]
        upper = [(.0190, mid1 - .004), (.0190, mid1 + .002), (.0150, mid1 + .0045)]
        z0, z1, count = mid1 + .007, head - .010, 6
        pitch = (z1 - z0) / count
        for k in range(count):
            a = z0 + pitch * k
            upper += [(.0116, a + .0006), (.0116, a + .0030)] if lv == 0 else [(.0116, a + .001)]
            upper += bead(a + .0036, a + pitch - .0006, .0130, .0190, (6, 3)[lv])
        upper += [(.0116, z1 + .0006), (.0150, head - .006), (.0190, head - .003), (.0190, head + .004)]
        for sx in (-1, 1):
            for sy in (-1, 1):
                x, y = sx * lx, sy * lx
                here = Matrix.Translation((x, y, 0.)) @ Matrix.Rotation(dice.uniform(0., 6.), 4, "Z")
                tree = f"{sx}{sy}"
                for name, line in (("leg", lower), ("leg", upper)): turned(kit, name, N, line, here, sides, lods, tree=tree, wear=False)
                for a, b in ((mid0, mid1), (head, high)): board(kit, "leg block", N, (b - a, block, block), standing((x, y, (a + b) / 2.)), .0016, lv, lods, tree=tree, soft=.0030)
                caster(kit, x, y, lv, lods, dice)
        # Rails between the blocks, with a bead along the lower edge, and a brace screwed across every corner inside.
        reach, thick = lx - block / 2. + .002, .018
        line = [(0., high - rail + .0040), (.0012, high - rail + .0010), (.0042, high - rail), (.0066, high - rail + .0016), (.0074, high - rail + .0046), (.0066, high - rail + .0076), (.0044, high - rail + .0092), (.0030, high - rail + .0104), (.0030, high - .001), (-.0150, high - .001),
                (-.0150, high - rail + .0040)]
        if lv: line = [(0., high - rail + .001), (.0062, high - rail + .001), (.0062, high - rail + .008), (.0030, high - rail + .0104), (.0030, high - .001), (-.0150, high - .001)]
        for turn in (0., 90., 180., 270.):
            place = Matrix.Rotation(math.radians(turn), 4, "Z") @ Matrix.Translation((0., -lx - .0070, 0.)) @ Matrix.Diagonal((1., -1., 1., 1.))
            moulding(kit, "rail", N, line, 2. * reach, place, lv, lods, tree=str(turn))
            corner = Matrix.Rotation(math.radians(turn), 4, "Z")
            c = lx - .0100
            pts = [(c, -c + .0600), (c, -c + .0310), (c - .0310, -c), (c - .0600, -c)]
            obj = plate(kit, "corner brace", "Prop_PinePallet", poly(pts[::-1]), lambda u, v, w=0., corner=corner: corner @ Vector((u, v, high - .004 + w)), edge(.040, .0008, 1), lv, lods, grown=(.7, .7), wear=False, tree=str(turn))
            if lv == 0:
                mid = Vector((c - .0455, -c + .0455, 0.))
                x_, z_ = Vector((.7071, .7071, 0.)), Vector((-.7071, .7071, 0.))
                plane = lambda u, v, w=0., corner=corner, mid=mid, x_=x_, z_=z_: corner @ (mid + x_ * u + Vector((0., 0., high - .024 + v)) + z_ * (w + .0002))
                for u in (-.0110, .0110): screw(kit, plane, (u, dice.uniform(-.004, .004)), .0036, STEEL, 0, lods, dice.uniform(0., 180.))
        plate(kit, "top", N, lambda d: rounded(.460 - 2. * d, .460 - 2. * d, .0120, (4, 1)[lv]), s.top(.660), thinner(THUMB, .022, lv), lv, lods, grown=(1., 0.), tree="top")
        # The shelf has its corners cut out round the legs.
        a, b = lx + block / 2. - .0060, lx - block / 2. + .0010
        pts = [(-b, -a), (b, -a), (b, -b), (a, -b), (a, b), (b, b), (b, a), (-b, a), (-b, b), (-a, b), (-a, -b), (-b, -b)]
        plate(kit, "shelf", N, pts, s.top(shelf), [(.0052, 0.), (.0022, -.0012), (.0004, -.0044), (0., -.0090), (.0004, -.0136), (.0022, -.0168), (.0052, -.0180)] if lv == 0 else [(.0040, 0.), (0., -.0060), (0., -.0120), (.0040, -.0180)], lv, lods, grown=(1., 0.), tree="shelf")
    end(kit, data)


def caster(kit, x, y, lv, lods, dice):
    """A brass cup on the foot of a leg, a fork that turns, a wheel of hard rubber."""
    here = Matrix.Translation((x, y, 0.))
    cup = [(.0060, .0330), (.0100, .0338), (.0158, .0372), (.0172, .0420), (.0180, .0520), (.0192, .0600), (.0196, .0618), (.0186, .0622), (.0166, .0560)] if lv == 0 else [(.0060, .0330), (.0168, .0390), (.0194, .0618), (.0166, .0600)]
    turned(kit, "caster cup", BRASS, cup, here, (18, 7)[lv], lods, wear=False, caps=(True, False))
    a = dice.uniform(-80., 80.)
    turn = here @ Matrix.Rotation(math.radians(a), 4, "Z")
    if lv == 0: turned(kit, "caster plate", BRASS, [(.0090, .0288), (.0104, .0300), (.0104, .0318), (.0060, .0330)], turn, 14, lods, wear=False)
    for side in (-1, 1):
        line = [(-.0040, .0290), (.0040, .0290), (.0066, .0160), (.0050, .0090), (.0010, .0076), (-.0024, .0100), (-.0052, .0200)]
        plane = lambda u, v, w=0., side=side, turn=turn: turn @ Vector((side * (.0066 + w), -.0040 + u * side, v))
        pts = line if side > 0 else mirrored(line)
        plate(kit, "caster fork", BRASS, poly(pts), plane, [(.0004, .0008), (0., .0004), (0., -.0008)], lv, lods, wear=False)
    wheel = turn @ Matrix.Translation((0., -.0044, .0120)) @ Matrix.Rotation(math.pi / 2., 4, "Y")
    turned(kit, "wheel", "Prop_Rubber", [(.0030, -.0052), (.0094, -.0050), (.0116, -.0034), (.0120, 0.), (.0116, .0034), (.0094, .0050), (.0030, .0052)] if lv == 0 else [(.0112, -.0048), (.0120, 0.), (.0112, .0048)], wheel, (18, 8)[lv], lods, wear=False)


def build_SideTableTurned(kit): side_table(kit)


# ------------------------------------------------------------ the low dresser
def dresser_low(kit):
    """Cherry, six lipped drawers in two rows of three, a moulding over four bracket feet."""
    data, dice, C = begin(kit, "Kit_DresserLow"), random.Random("low dresser"), "Prop_WoodCherry"
    cx, yb, foot, z0, z1 = .680, .240, .075, .107, .755
    face = -.2128
    front = s.front(face)
    for lv, lods in LEVELS:
        more = dict(lv=lv, lods=lods)
        for sx in (-1, 1):
            slab(kit, "side", C, (min(sx * .661, sx * cx), face + .019, foot + .004), (max(sx * .661, sx * cx), yb, z1), "z", tree=f"s{sx}", **more)
            slab(kit, "frame stile", C, (min(sx * .645, sx * cx), face, z0 - .010), (max(sx * .645, sx * cx), face + .0185, z1), "z", tree=f"f{sx}", **more)
        slab(kit, "frame middle", C, (-.020, face, z0), (.020, face + .0185, z1), "z", ease=.0006, tree="mid", wear=False, **more)
        rows, z, rails = [.200, .175, .153], z0 + .030, [(z0 - .010, z0 + .030)]
        for h in rows:
            z += h
            rails.append((z, min(z1, z + .030)))
            z += .030
        for a, b in rails:
            for sx in (-1, 1): slab(kit, "frame rail", C, (min(sx * .020, sx * .645), face, a), (max(sx * .020, sx * .645), face + .0185, b), "x", ease=.0006, tree=f"r{a}{sx}", wear=False, **more)
        z = z0 + .030
        for k, h in enumerate(rows):
            for sx in (-1, 1):
                at = lipped(kit, C, front, (sx * .3325, z + h / 2.), (.625 + .018, h + .018), lv, lods, f"d{k}", turn=(0., .12, 0.)[k] * sx)
                for px in (-.165, .165): bail(kit, lambda u, v, o=0., at=at: at(u, v, .0112 + o), (px, .004), .072, lv, lods, style="bat", drop=.026)
            z += h + .030
        plate(kit, "top", C, lambda d: rounded(1.400 - 2. * d, .480 - 2. * d, .0030, (3, 1)[lv]), s.top(.780), thinner(OGEE, .025, lv), lv, lods, grown=(1., 0.), tree="top")
        line = [(-.014, .0), (.0140, .0), (.0140, .0100), (.0134, .0140), (.0116, .0184), (.0086, .0222), (.0050, .0250), (.0030, .0268), (.0026, .0290), (0., .0300), (0., .0322), (-.014, .0322)]
        swept(kit, "base moulding", C, [(-cx, yb - .0016), (-cx, face - .0060), (cx, face - .0060), (cx, yb - .0016)], [(p if p > 0. else min(p, -.0008), foot + q) for p, q in (line if lv == 0 else line[:3] + line[4:9:2] + line[10:])], s.top(0.), lv, lods, closed=False, tree="base")
        # Four feet, each of two boards mitred at the corner and cut to a bracket.
        fy, fx, n = face - .0100, cx + .004, (8, 3)[lv]
        cut = [(.050, 0.)] + [(.050 + .018 * (1. - math.cos(a)) , .024 * math.sin(a)) for a in (math.pi / 2. * k / n for k in range(1, n + 1))] + [(.088, .0300), (.110, .0345), (.126, .0440), (.135, .0580), (.135, foot)]
        bracket_ = lambda u, way: [(u + way * p, q) for p, q in ([(0., 0.)] + cut + [(0., foot)])][::way]
        for sx in (-1, 1):
            plate(kit, "foot", C, bracket_(sx * fx, -sx), s.front(fy), edge(.020, .0016, (2, 1)[lv]), lv, lods, grown=(1., 0.), tree=f"f{sx}")
            plane = s.right(fx) if sx > 0 else s.left(-fx)
            for y, way in ((fy + .020, 1), (yb, -1)):
                plate(kit, "foot", C, bracket_(sx * y, sx * way), plane, edge(.020, .0016, (2, 1)[lv]), lv, lods, grown=(1., 0.), tree=f"g{sx}{way}")
            slab(kit, "rear foot", C, (min(sx * (fx - .120), sx * (fx - .020)), yb - .020, 0.), (max(sx * (fx - .120), sx * (fx - .020)), yb, foot), "x", tree=f"h{sx}", **more)
            pts = [(sx * (fx - .020), fy + .020), (sx * (fx - .070), fy + .020), (sx * (fx - .020), fy + .070)]
            plate(kit, "glue block", "Prop_PinePallet", poly(pts[::-1] if sx > 0. else pts), s.top(foot), [(0., 0.), (0., -.060)], lv, lods, wear=False, tree=f"{sx}")
        place = Matrix.Translation((0., .0150, foot + .0045)) @ Matrix(((1., 0., 0., 0.), (0., -1., 0., 0.), (0., 0., -1., 0.), (0., 0., 0., 1.)))
        fibre(kit, "dust board", (1.320, .420), place, .004, lv, lods, HARDBOARD, 7.)
        behind = back(kit, -cx + .012, cx - .012, foot + .006, z1, .2372, lv, lods, dice)
        sticker(kit, behind, (-.360, .135), (.105, .084), "maker", lv, lods, 1.6)
    end(kit, data)


def build_DresserLow(kit): dresser_low(kit)


# ------------------------------------------------------------ the credenza of plastic laminate
def laminate(kit):
    """Office furniture of 1989: chipboard with a skin of beige laminate, whose brown core shows as a hair line at every glued edge; pulls of
    chrome wire, a lock in each small drawer, a vinyl kick below."""
    data, dice = begin(kit, "Kit_Credenza_Laminate"), random.Random("laminate")
    LAM, VINYL, CHROME, CORE = "Prop_LaminateBeige", "Prop_Vinyl", "Prop_Chrome", "Prop_SteelBrown"
    kitlib.register_slot(VINYL, (.02, .02, .02), .5)
    kitlib.register_slot(CHROME, (.60, .60, .60), .12)
    W, D, H, top = 1.524, .508, .741, .712
    xo, xi, face, carc, yb = .750, .731, -.239, -.220, .254
    kick, rev, xf = .076, .003, .7485
    for lv, lods in ((0, "0"), (1, "1"), (2, "2")):
        more = dict(lv=min(lv, 1), lods=lods)
        plane = s.top(H)
        L = (lambda d: rounded(W - 2. * d, D - 2. * d, max(.0030 - d, 2e-5), (3, 1)[lv > 0]))
        if lv < 2:
            plate(kit, "top", LAM, L, plane, [(.0014, 0.), (.0004, -.0006), (0., -.0018), (0., -.0278), (.0012, -.0290)] if lv == 0 else [(.0010, 0.), (0., -.0012), (0., -.0290)], lv, lods, grown=(1., 0.), tree="top")
            if lv == 0:
                # The line of the top sheet's edge all round, and of the strip's below.
                for o0, o1 in ((-.0019, -.0026), (-.0268, -.0274)):
                    a, b = ([plane(u, v, o) for u, v in L(-.00015)] for o in (o0, o1))
                    Body().rings([a, b]).made(kit, "core line", worn(CORE), lods, wear=False)
        else: slab(kit, "top", LAM, (-W / 2., -D / 2., top), (W / 2., D / 2., H), "x", lv=1, lods=lods)
        if lv == 2:
            slab(kit, "case", LAM, (-xo, face, kick), (xo, yb, top), "x", lv=1, lods=lods)
            slab(kit, "plinth", VINYL, (-.699, -.188, 0.), (.699, .244, kick), "x", lv=1, lods=lods)
            continue
        for sx in (-1, 1):
            slab(kit, "side", LAM, (min(sx * xi, sx * xo), carc, kick), (max(sx * xi, sx * xo), yb, top), "z", tree=f"s{sx}", **more)
            slab(kit, "partition", LAM, (sx * .3485 - .0095, carc + .0018, kick + .0012), (sx * .3485 + .0095, .236, top), "z", tree=f"p{sx}", **more)
            slab(kit, "drawer rail", LAM, (min(sx * .358, sx * xi), carc + .0010, .5400), (max(sx * .358, sx * xi), carc + .050, .5590), "x", tree=f"r{sx}", **more)
        slab(kit, "bottom", LAM, (-xi, carc + .0010, kick), (xi, .2420, kick + .019), "x", tree="bottom", **more)
        slab(kit, "top rail", LAM, (-xi, carc + .0010, top - .019), (xi, carc + .050, top), "x", tree="rail", **more)
        # Fronts that lie over the case; nobody hung the right door quite straight.
        fronts = []
        y0, y1 = kick + .0015, top - rev
        box0 = y1 - .152
        for sx in (-1, 1):
            a, b = sorted((sx * .350, sx * xf))
            fronts += [(a, box0, b, y1, 0., "pull", sx), (a, y0, b, box0 - rev, 0., "file", sx)]
            a, b = sorted((sx * rev / 2., sx * (.350 - rev)))
            fronts.append((a, y0, b, y1, .11 if sx > 0 else 0., "door", sx))
        for a, c0, b, d0, turn, kind, sx in fronts:
            c, n = math.cos(math.radians(turn)), math.sin(math.radians(turn))
            hx = b if sx > 0 else a
            sunk = .0008 * own(kind, sx)
            at = lambda u, v, o=0., c=c, n=n, hx=hx, c0=c0, sunk=sunk: s.front(carc)(hx + (u - hx) * c - (v - c0) * n, c0 + (u - hx) * n + (v - c0) * c, o - sunk * (o > .01))
            loop = lambda d, a=a, b=b, c0=c0, d0=d0: rounded(b - a - 2. * d, d0 - c0 - 2. * d, max(.0012 - d, 2e-5), 1, ((a + b) / 2., (c0 + d0) / 2.))
            plate(kit, "front", LAM, loop, at, [(.0010, 0.), (.0003, -.0004), (0., -.0012), (0., -.0190)] if lv == 0 else [(.0008, 0.), (0., -.0010), (0., -.0190)], lv, lods, grown=(0., 1.), tree=f"{kind}{sx}", back=False, out=.0190)
            if lv == 0:
                ring = [[at(u, v, o) for u, v in loop(-.00012)] for o in (.0176, .0171)]
                Body().rings(ring).made(kit, "core line", worn(CORE), lods, wear=False)
            over = lambda u, v, o=0., at=at: at(u, v, .0190 + o)
            x, y = (a + b) / 2., (c0 + d0) / 2.
            if kind == "door": wire(kit, over, (sx * (rev / 2. + .042), y1 - .105), lv, lods, CHROME, True)
            else: wire(kit, over, (x, y if kind == "pull" else box0 - rev - .085), lv, lods, CHROME, False)
            if kind == "pull" and lv == 0: keyhole(kit, over, (x + sx * .125, y), lods, CHROME)
        slab(kit, "toe kick", VINYL, (-.699, -.188, 0.), (.699, -.170, kick), "x", ease=.0010, tree="kick", **more)
        slab(kit, "rear plinth", VINYL, (-.681, .2260, 0.), (.681, .2440, kick), "x", tree="rear", **more)
        for sx in (-1, 1): slab(kit, "kick end", VINYL, (min(sx * .681, sx * .699), -.170, 0.), (max(sx * .681, sx * .699), .2440, kick), "y", tree=f"k{sx}", **more)
        behind = back(kit, -xi, xi, kick + .010, top, .2440, lv, lods, dice)
        sticker(kit, behind, (.420, .160), (.105, .084), "maker", lv, lods, -1.4)
        if lv == 0: dots(kit, "cable hole", worn("Prop_SteelBlack"), behind, [(-.300, -.150)], .0300, lods, 24, .0004)
    for key in ("lodDistances", "budget", "station"):
        if key in data: kit.meta[key] = data[key]
    end(kit, data)


def wire(kit, plane, at, lv, lods, slot, upright, span=.102, out=.028, radius=.004):
    """A pull bent from wire, with a small rose at either foot."""
    turn = (lambda u, v: (at[0] + v, at[1] + u)) if upright else (lambda u, v: (at[0] + u, at[1] + v))
    h, r = span / 2., .008
    arc_ = [(h - r + r * math.sin(a), out - r + r * math.cos(a)) for a in (math.pi / 2. * k / (4, 1)[lv] for k in range((4, 1)[lv], -1, -1))]
    line = [(h, -.002)] + arc_ + [(-u, o) for u, o in arc_[::-1]] + [(-h, -.002)]
    cable(kit, "pull", slot, [plane(*turn(u, 0.), o) for u, o in line], radius, (10, 5)[lv], lods, TOUCHED)
    if lv: return
    x, y, z = plane(1., 0.) - plane(0., 0.), plane(0., 1.) - plane(0., 0.), plane(0., 0., 1.) - plane(0., 0., 0.)
    for u in (-h, h): turned(kit, "pull rose", slot, [(.0062, 0.), (.0060, .0012), (.0044, .0026)], Matrix.Translation(plane(*turn(u, 0.), 0.)) @ Matrix((x, y, z)).transposed().to_4x4(), 12, lods, wear=False, caps=(False, True))


def build_Credenza_Laminate(kit): laminate(kit)
