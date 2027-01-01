"""What came on a truck, for the Unreal build only: a cleated plywood crate on skids, a pallet that has been used for years, a cabinet that
somebody knocked together from plywood for a store room.

Unity's sizes, collision, stands and heaps stay, and so do the stencils on the crate, which are Unity's own pictures in Unity's own places
(Tools/Blender/frontrooms_kit/assets/{crate,pallet,ply_cabinet}.py). What was looked up is in the job's research.md.
"""
import math
import random

from mathutils import Matrix, Vector

import kitlib
import unreal_shapes as s
from unreal_shapes import cable, curve, rounded, tell
from unreal_home_wood import (LEVELS, along, board, crack, dots, edge, fibre, grain, plate, ply, poly, rect, screw, shift, slab, sticker, turned)
from unreal_wear import TOUCHED, use, worn

MODELS = {"crate": ("Kit_Crate", "A"), "pallet": ("Kit_Pallet", "A"), "ply_cabinet": ("Kit_PlyCabinet", "A"),
          "structures_pallet_load_wrapped": ("Kit_PalletLoad_Wrapped", "A"), "structures_pallet_load_wrapped_high": ("Kit_PalletLoad_Wrapped_High", "A")}
SMOOTH_ANGLE = 32.
VARIANTS = {}
PINE, PLY, NAIL, INK, CHROME, FLAKE = "Prop_PinePallet", "Prop_Plywood", "Prop_SteelBlack", "Prop_StencilBlack", "Prop_Chrome", "Prop_Chipboard"
for _slot, _look, _rough in ((INK, (.02, .02, .02), .8), (CHROME, (.60, .60, .60), .12), (FLAKE, (.34, .25, .15), .85)): kitlib.register_slot(_slot, _look, _rough)


def begin(kit, base):
    use(kit)
    grain(kit)
    return s.dress(kit, base)


# ------------------------------------------------------------ the crate
def crate(kit):
    """Sheathing plywood nailed to a frame of pine on every side, two runners below for the fork of a truck."""
    data, dice = begin(kit, "Kit_Crate"), random.Random("crate")
    W, D, H, T, B = .960, .800, .750, .020, .080
    cx, cy, z0, z1 = W / 2. - T, D / 2. - T, .060, .730
    for lv, lods in LEVELS:
        dice, more, heads = random.Random("crate"), dict(lv=lv, lods=lods), {}

        def nailed(key, plane, u0, u1, v, step=.095):
            """Two staggered rows along a cleat, hand driven."""
            n = max(2, round((u1 - u0 - .05) / step))
            for k in range(n + 1): heads.setdefault(key, (plane, []))[1].append((u0 + .025 + (u1 - u0 - .05) * k / n + dice.uniform(-.006, .006), v + (.017 if k % 2 else -.017) + dice.uniform(-.005, .005)))

        # The sheets: the front one shows its face, every one bellies a little between the cleats.
        sheets = (("front", s.front(-cy), (2. * cx, z1 - z0)), ("back", s.back(cy), (2. * cx, z1 - z0)), ("right", s.right(cx), (2. * cy, z1 - z0)), ("left", s.left(-cx), (2. * cy, z1 - z0)))
        for key, plane, (w, h) in sheets:
            plate(kit, "sheet", PLY, rect(-w / 2., z0, w / 2., z1), plane, [(0., 0.), (0., -.0095)], lv, lods, grown=(1., 0.) if key in ("front", "back") else (0., 1.), tree=key, back=False, wear=False)
        plate(kit, "sheet", PLY, rect(-cx, -cy, cx, cy), s.top(z1), [(0., 0.), (0., -.0095)], lv, lods, grown=(1., 0.), tree="lid", back=False, wear=False)
        plate(kit, "sheet", PLY, rect(-cx + .001, -cy + .001, cx - .001, cy - .001), lambda u, v, w=0.: Vector((u, -v, z0 + .0012 - w)), [(0., 0.), (0., -.0095)], lv, lods, grown=(1., 0.), tree="floor", back=False, wear=False)

        def cleat(key, plane, u0, v0, u1, v1, upright, out=0., thick=T, off=True, nails=True):
            """A sawn board on a side: its ends never quite meet the next one, its face is as the saw left it."""
            long, wide = (v1 - v0, u1 - u0) if upright else (u1 - u0, v1 - v0)
            long -= dice.uniform(.0004, .0024)
            du, dv, turn = dice.uniform(-.0010, .0010), dice.uniform(-.0010, .0010), dice.uniform(-.14, .14)
            o = plane(0., 0., 0.)
            x, y, z = plane(1., 0.) - o, plane(0., 1.) - o, plane(0., 0., 1.) - o
            frame = Matrix((x, y, z)).transposed().to_4x4()
            place = Matrix.Translation(plane((u0 + u1) / 2. + du, (v0 + v1) / 2. + dv, out + thick / 2.)) @ frame @ Matrix.Rotation(math.radians((90. if upright else 0.) + turn), 4, "Z")
            board(kit, "cleat", PINE, (long, wide - dice.uniform(0., .003), thick - dice.uniform(0., .0008)), place, .0016, lv, lods, tree=key, soft=.0009, bow=dice.uniform(-.0006, .0004))
            if nails:
                face = lambda u, v, w=0.: plane(u, v, out + thick + w)
                if upright: nailed(key[0] + "v" + str(out), lambda u, v, w=0.: face(v, u, w), v0, v1, (u0 + u1) / 2.)
                else: nailed(key[0] + "h" + str(out), face, u0, u1, (v0 + v1) / 2.)
            return lambda u, v, w=0.: plane(u, v, out + thick + w)

        half, hz = W / 2., z1 - z0
        for key, plane, middle in (("f", s.front(-cy), False), ("b", s.back(cy), True)):
            for sx in (-1, 1): cleat(key + f"v{sx}", plane, min(sx * half, sx * (half - B)), z0, max(sx * half, sx * (half - B)), z1, True)
            for v, tail in ((z0, "low"), (z1 - B, "high")): cleat(key + tail, plane, -half + B, v, half - B, v + B, False)
            if middle: cleat(key + "mid", plane, -B / 2., z0 + B, B / 2., z1 - B, True)
        for key, plane in (("r", s.right(cx)), ("l", s.left(-cx))):
            for sy in (-1, 1): cleat(key + f"v{sy}", plane, min(sy * cy, sy * (cy - B)), z0, max(sy * cy, sy * (cy - B)), z1, True)
            for v, tail in ((z0, "low"), (z1 - B, "high")): cleat(key + tail, plane, -cy + B, v, cy - B, v + B, False)
            # The batten one lifts it by stands on the two upright ones.
            g = z0 + hz * .80
            cleat(key + "grab", plane, -cy, g - .025, cy, g + .025, False, out=T, nails=False)
            for sy in (-1, 1):
                for k in (-1, 1): heads.setdefault(key + "g", (lambda u, v, w=0., plane=plane: plane(u, v, 2. * T + w), []))[1].append((sy * (cy - B / 2.) + k * .018, g + k * .008 + dice.uniform(-.003, .003)))
        lid = s.top(z1)
        for sy in (-1, 1): cleat(f"t{sy}", lid, -half, min(sy * D / 2., sy * (D / 2. - B)), half, max(sy * D / 2., sy * (D / 2. - B)), False)
        for x in (-(half - B / 2.), 0., half - B / 2.): cleat(f"tm{x}", lid, x - B / 2., -D / 2. + B, x + B / 2., D / 2. - B, True)
        if lv == 0:
            for key, (plane, points) in heads.items(): dots(kit, "nails", worn(NAIL), plane, points, .0034, lods, 7, .0004)
            # Some nails split the wood.
            for plane, at, turn, long in ((s.front(-cy - T), (-.4560, z1 - .003), -91., .085), (s.front(-cy - T), (.3960, z0 + .034), 1.5, -.110), (s.right(cx + T), (.3060, z0 + .003), 89., .070), (lid_top := s.top(H), (.4780, -.3760), 181., .120), (lid_top, (-.4780, .3420), 2., .060)):
                crack(kit, plane, at, long, .0021, turn, dice, lods)
        # The runners: cut off slanting at both ends so that they slide.
        for sy in (-1, 1):
            line = [(-half + .030, 0.), (half - .030, 0.), (half, .024), (half, .0600), (-half, .0600), (-half, .024)]
            plate(kit, "runner", PINE, poly(line), s.front(sy * .265 - .045), edge(.090, .0026, (2, 1)[lv]), lv, lods, grown=(1., 0.), tree=f"run{sy}")
        # Unity's stencils, where Unity has them.
        zf, flip = z0 + hz * .55, lambda q: (q[2], q[1], q[0], q[3])
        fragile, up, dry = (.02, .56, .92, .98), (0., 0., .38, .5), (.60, 0., .88, .5)
        for w, h, at, facing, uv in ((.74, .1725, (0., -cy - .0007, zf), "-y", fragile), (.38, .25, (cx + .0007, 0., z0 + hz * .40), "+x", flip(up)), (.27, .24, (-cx - .0007, -.02, z0 + hz * .42), "-x", dry), (.30, .197, (-.20, cy + .0007, z0 + hz * .58), "+y", flip(up))):
            tell(kit.quad(w, h, at, INK, facing=facing, uv_rect=uv, name="stencil"), lods, wear=False)
    s.fits(kit, data)


def build_Crate(kit): crate(kit)


# ------------------------------------------------------------ the pallet
def pallet(kit):
    """Seven boards on three notched stringers, three below. It has been dropped, run into and mended."""
    data = begin(kit, "Kit_Pallet")
    for lv, lods in LEVELS: timbers(kit, lv, lods, "pallet", 1.200, 1.000, .020, .105, .019, (.140, .092, .088, .096, .086, .094, .138), True)
    s.fits(kit, data)


def timbers(kit, lv, lods, seed, L, Wd, low, high, thick, widths, broken, slopes=(1., 0., -1.), notches=((-.405, -.145), (.145, .405))):
    """The wood of a stringer pallet. broken: one corner of it was run into."""
    dice = random.Random(seed)
    deck = low + high
    rows = (-Wd / 2. + .019, 0., Wd / 2. - .019)
    gaps = [dice.uniform(.85, 1.15) for _ in range(len(widths) - 1)]
    k = (L - sum(widths)) / sum(gaps)
    boards, x = [], -L / 2.
    for i, w in enumerate(widths):
        boards.append((x + w / 2., w, dice.uniform(-.5, .5), dice.uniform(-.45, .45), dice.uniform(-.0022, 0.), dice.uniform(-.004, .004), dice.uniform(0., .008)))
        if i < len(gaps): x += w + gaps[i] * k
    dice = random.Random(seed + " wear")
    if lv == 2:
        for j, y in enumerate(rows): slab(kit, "stringer", PINE, (-L / 2., y - .019, low), (L / 2., y + .019, deck), "x", lv, lods, tree=f"s{j}")
        for i, (cx, w, *_) in enumerate(boards): slab(kit, "deck board", PINE, (cx - w / 2., -Wd / 2., deck), (cx + w / 2., Wd / 2., deck + thick), "y", lv, lods, tree=f"d{i}")
        return
    # Stringers: a notch for the fork on either side of the middle, round where the cutter turned.
    n = (5, 2)[lv]
    def notch(a, b, deep=.036, r=.020):
        return [(a, 0.)] + [(a + .004 + r - r * math.cos(t), deep - r + r * math.sin(t)) for t in (math.pi / 2. * j / n for j in range(n + 1))] + [(b - .004 - r + r * math.sin(t), deep - r + r * math.cos(t)) for t in (math.pi / 2. * j / n for j in range(n + 1))] + [(b, 0.)]
    line = [(-L / 2., 0.)] + [p for a, b in notches for p in notch(a, b)] + [(L / 2., 0.), (L / 2., high), (-L / 2., high)]
    for j, y in enumerate(rows):
        plate(kit, "stringer", PINE, poly(line), s.front(y - .019, dice.uniform(-.004, .004) if broken else 0., low), edge(.038, .0022, (2, 1)[lv]), lv, lods, grown=(1., 0.), tree=f"s{j}", wear=lv == 0)
    # A piece nailed beside the middle one, where it had cracked through the notch.
    board(kit, "mend", PINE, (.420, .084, .034), shift((.290, .0372, low + high * .57), (90., 0., 0.)), .0020, lv, lods, tree="mend", cut=((.10, 0.), (-.06, 0.)))
    points = []
    for i, (cx, w, twist, yaw, thin, dy, short) in enumerate(boards):
        t, length = thick + thin, Wd - short
        lift = w / 2. * math.sin(math.radians(abs(twist)))
        place = Matrix.Translation((cx, dy, deck + t / 2. - .0006 - lift)) @ Matrix.Rotation(math.radians(yaw), 4, "Z") @ Matrix.Rotation(math.radians(twist), 4, "Y")
        plane = lambda u, v, o=0., place=place, t=t: place @ Vector((u, v, t / 2. + o))
        if i == 0 and broken:
            # Run into: the corner split off along the grain and snapped across.
            hw, hl = w / 2., length / 2.
            jag = [(-hw, -hl + .131), (-hw + .009, -hl + .121), (-hw + .013, -hl + .126), (-hw + .022, -hl + .105), (-hw + .030, -hl + .109), (-hw + .038, -hl + .088), (-hw + .047, -hl + .090), (-hw + .053, -hl + .061), (-hw + .058, -hl + .066), (-hw + .061, -hl + .024), (-hw + .066, -hl)]
            if lv: jag = jag[::3] + jag[-1:]
            plate(kit, "deck board", PINE, [(hw, -hl), (hw, hl), (-hw, hl)] + jag, plane, edge(t, .0006, 1), lv, lods, grown=(0., 1.), tree=f"d{i}", wear=False)
        else:
            taper = (w * dice.uniform(.965, 1.), t) if i in (2, 5) else None
            board(kit, "deck board", PINE, (length, w, t), place @ Matrix.Rotation(math.pi / 2., 4, "Z"), .0024, lv, lods, tree=f"d{i}", taper=taper, soft=.0014, warp=dice.uniform(-.3, .3))
        for y in rows:
            m = 3 if w > .12 else 2
            for j in range(m):
                u = (j - (m - 1) / 2.) * w * .55 / max(m - 1, 1)
                if broken and i == 0 and y < 0. and j == 0: continue
                points.append((plane, u + dice.uniform(-.004, .004), y - dy + dice.uniform(-.009, .009)))
        ends = {1: (.150, 1), 3: (.090, -1), 4: (.210, 1), 6: (.120, -1)}
        if lv == 0 and i in ends:
            long, side = ends[i]
            split = random.Random(f"{seed} split {i}")
            crack(kit, plane, (split.uniform(-.25, .25) * w, side * (length / 2. - .001)), long, .0028, -90. * side + split.uniform(-2., 2.), split, lods)
    if lv == 0:
        by = {}
        for plane, u, v in points: by.setdefault(id(plane), (plane, []))[1].append((u, v))
        for plane, where in by.values(): dots(kit, "nails", worn(NAIL), plane, where, .0038, lods, 8, .0003)
        side = s.front(rows[0] - .019)
        crack(kit, side, (notches[0][0] + .007, low + .039), .150, .0026, 4., dice, lods)
        crack(kit, side, (L / 2. - .004, low + high * .6), .180, .0022, 178., dice, lods)
        if broken:
            # The nail the corner was torn from, bent over.
            at = (-L / 2. + .024, rows[0] + .003)
            cable(kit, "bent nail", worn(NAIL), [(at[0], at[1], deck - .004), (at[0], at[1], deck + .008), (at[0] + .003, at[1] - .001, deck + .0125), (at[0] + .012, at[1] - .003, deck + .0145)], .0015, 6, lods)
    # Below: the end boards have their inner edge planed off for the wheels of a pallet jack.
    for q, slope in enumerate(slopes):
        cx = -L / 2. + .0675 + (L - .135) * q / (len(slopes) - 1)
        line = [(-.0675, 0.), (.0675, 0.), (.0675, low), (-.0675, low)]
        if slope > 0.: line = [(-.0675, 0.), (.0675 - .019, 0.), (.0675, low * .6), (.0675, low), (-.0675, low)]
        if slope < 0.: line = [(-.0675 + .019, 0.), (.0675, 0.), (.0675, low), (-.0675, low), (-.0675, low * .6)]
        length = Wd - dice.uniform(0., .004)
        obj = plate(kit, "bottom board", PINE, poly(line), s.front(-length / 2., cx), edge(length, .0012, 1), lv, lods, tree=f"b{q}", wear=lv == 0)
        along(kit, obj, (0., 1., 0.), (1., 0., 0.))


def build_Pallet(kit): pallet(kit)


# ------------------------------------------------------------ the plywood cabinet
def ply_cabinet(kit):
    """Somebody made it with a circular saw: raw plywood whose edges show their plies, screws in the top, hinges screwed on from outside."""
    data, dice = begin(kit, "Kit_PlyCabinet"), random.Random("ply cabinet")
    W, D, H, T, kick, deep = .900, .450, 1.200, .018, .075, .060
    door_y, yb, top, gap = -D / 2. + .002, D / 2., H - .018, .003
    yf = door_y + T
    for lv, lods in LEVELS[:1]:                          # Unity has one level of it, and the game looks for that one
        side = [(yf + deep, 0.), (yb, 0.), (yb, top), (yf, top), (yf, kick), (yf + deep, kick)]
        ply(kit, "side", PLY, side, s.right(W / 2.), T, lv, lods, tree="r")
        ply(kit, "side", PLY, [(-u, v) for u, v in reversed(side)], s.left(-W / 2.), T, lv, lods, tree="l")
        ply(kit, "top", PLY, rect(-W / 2., -D / 2., W / 2., D / 2.), s.top(H), T, lv, lods, grown=(1., 0.), tree="top")
        slab(kit, "bottom", PLY, (-W / 2. + T, yf, kick), (W / 2. - T, yb - .007, kick + T), "x", lv, lods, tree="bottom", ease=.0008)
        slab(kit, "toe kick", PLY, (-W / 2. + T, yf + deep, 0.), (W / 2. - T, yf + deep + T, kick), "x", lv, lods, tree="kick", ease=.0008)
        place = Matrix.Translation((0., yb - .0010, top / 2.)) @ Matrix(((-1., 0., 0., 0.), (0., 0., 1., 0.), (0., 1., 0., 0.), (0., 0., 0., 1.)))
        fibre(kit, "back panel", (W - 2. * T - .001, top - .002), place, .006, lv, lods, FLAKE, 3.2)
        wide = (W - 2. * gap) / 2. - gap / 2. + gap / 2.
        for sx in (-1, 1):
            sag, turn = (-.0016, .14) if sx > 0 else (0., 0.)
            z0, z1 = kick + gap + sag, top - gap + sag
            x0, x1 = (gap / 2., gap / 2. + wide) if sx > 0 else (-gap / 2. - wide, -gap / 2.)
            c, n = math.cos(math.radians(turn)), math.sin(math.radians(turn))
            hx, hz = sx * W / 2., z0
            front = s.front(door_y)
            at = lambda u, v, o=0., c=c, n=n, hx=hx, hz=hz: front(hx + (u - hx) * c - (v - hz) * n, hz + (u - hx) * n + (v - hz) * c, o)
            ply(kit, "door", PLY, rect(x0, z0, x1, z1 - .002), at, T, lv, lods, tree=f"d{sx}")
            # A pull bent from a bar, with a foot at either end.
            px, pz = sx * (gap / 2. + .045), z1 - .160
            out = .0272
            line = [(px, pz - .048, 0.), (px, pz - .048, out - .012), (px, pz - .0445, out - .0035), (px, pz - .036, out), (px, pz, out + .0006), (px, pz + .036, out), (px, pz + .0445, out - .0035), (px, pz + .048, out - .012), (px, pz + .048, 0.)]
            cable(kit, "pull", CHROME, curve([at(*p) for p in line], (3, 1)[lv]), .0042, (10, 5)[lv], lods, TOUCHED)
            if lv == 0:
                for v in (-.048, .048):
                    o = at(0., 0.)
                    turned(kit, "pull foot", CHROME, [(.0072, 0.), (.0070, .0014), (.0052, .0022)], Matrix.Translation(at(px, pz + v)) @ Matrix((at(1., 0.) - o, at(0., 1.) - o, at(0., 0., 1.) - o)).transposed().to_4x4(), 14, lods, wear=False, caps=(False, True))
            # Hinges from outside: a leaf on the door, the barrel on the corner, a leaf on the side.
            for hz_ in (z0 + .110, z1 - .110):
                long, width = .064, .0210
                for plane, centre, half in ((at, (sx * (W / 2. - .0048 - width / 2.), hz_), width), (s.right(W / 2.) if sx > 0 else s.left(-W / 2.), (sx * (door_y + .0048 + .0125), hz_), .0250)):
                    plate(kit, "hinge leaf", CHROME, lambda d, centre=centre, half=half: [(centre[0] + p, centre[1] + q) for p, q in rounded(half - 2. * d, long - 2. * d, .0030, (3, 1)[lv])], plane, [(.0004, .0015), (0., .0011), (0., 0.)], lv, lods, back=False, wear=False)
                    if lv == 0:
                        for q, r in ((-.022, .003), (0., -.004), (.022, .003)): screw(kit, lambda u, v, o=0., plane=plane: plane(u, v, o + .0015), (centre[0] + r, centre[1] + q), .0031, CHROME, 0, lods, dice.uniform(0., 180.), round_=True, cross=True)
                turned(kit, "hinge barrel", CHROME, [(.0042, -long / 2.), (.0042, -.0110), (.0034, -.0108), (.0034, -.0104), (.0042, -.0102), (.0042, .0102), (.0034, .0104), (.0034, .0108), (.0042, .0110), (.0042, long / 2.)] if lv == 0 else [(.0042, -long / 2.), (.0042, long / 2.)],
                       Matrix.Translation((sx * (W / 2. + .0010), door_y - .0008, hz_)), (10, 6)[lv], lods, wear=False)
        if lv == 0:
            # Black screws along the top, driven a little too deep.
            plane = s.top(H)
            for sx in (-1, 1):
                for y in (-.190, -.060, .075, .195): screw(kit, plane, (sx * (W / 2. - T / 2. + dice.uniform(-.002, .002)), y + dice.uniform(-.01, .01)), .0042, worn(NAIL), 0, lods, dice.uniform(0., 180.), round_=False, cross=True, sunk=-.0001)
            for plane, side_ in ((s.right(W / 2.), 1.), (s.left(-W / 2.), -1.)):
                for y in (-.120, .030, .180): screw(kit, plane, (side_ * y + dice.uniform(-.01, .01), kick + T / 2. + dice.uniform(-.002, .002)), .0042, worn(NAIL), 0, lods, dice.uniform(0., 180.), round_=False, cross=True, sunk=-.0001)
            dots(kit, "nails", worn(NAIL), s.back(yb - .0010), [(u, v) for u in (-.420, .420) for v in (.06, .24, .43, .61, .80, .97, 1.14)] + [(u, 1.165) for u in (-.28, -.1, .1, .28)], .0020, lods, 7, .0003)
        sticker(kit, s.front(door_y), (.395, top - .055), (.056, .029), "asset", lv, lods, 1.2)
    for part in kit.parts: part["fr_stands"] = True
    s.fits(kit, data)


def build_PlyCabinet(kit): ply_cabinet(kit)


# ------------------------------------------------------------ goods on a pallet, wrapped by hand
def load(kit, variant):
    """Cartons on a pallet under stretch film. Unity paints the cartons through the film; here the film also lies on them as film does: a
    pillow over every carton, a valley at every joint, pulls that run round the stack, pleats gathered into the rope at the deck."""
    import _struct_dock as dock
    from mathutils import noise
    import bmesh
    name = "Kit_PalletLoad_Wrapped" + ("" if variant == "low" else "_High")
    data, dice = begin(kit, name), random.Random(name)
    FILM, CARD, TAPE = "Prop_PalletFilm", "Prop_Cardboard", "Prop_TapeBeige"
    for slot, look in ((FILM, (.45, .37, .27)), (CARD, (.42, .29, .16)), (TAPE, (.57, .45, .27))): kitlib.register_slot(slot, look, .6)
    layout = dock.load_layout(variant)
    top, low, pad, deck = layout[-1]["y1"], dock.FILM_Y0, dock.SHELL_PAD, .1260      # Unity's film ran on through the deck boards
    L, Wd = dock.PAL
    span = dock.film_span(top)
    seed = {"low": 3.1, "high": 9.4}[variant]
    for lv, lods in ((0, "0"), (1, "1"), (2, "2")):
        dice = random.Random(name)
        timbers(kit, lv, lods, name, L, Wd, .016, .095, .016, (.140, .089, .089, .140, .089, .089, .140), False, (1., 0., 0., 0., -1.) if lv < 2 else (0., 0.), ((-.445, -.215), (.215, .445)))
        mesh = bmesh.new()
        uv = mesh.loops.layers.uv.new("UVMap")
        step_u, step_v = (.030, .085, 9.)[lv], (.030, .084, 9.)[lv]
        foot = deck + .0012
        rows_n = max(1, round((top - .012 - foot) / step_v))
        rows_v = [foot + (top - .012 - foot) * k / rows_n for k in range(rows_n + 1)]
        over = (.14, .35, .7, 1.) if lv == 0 else (.35, 1.)
        for side, c, d, long, n in dock._faces():
            joints = []
            hx = abs(d[0]) > .5
            for layer in layout:
                cuts = layer["xs"] if hx else layer["zs"]
                joints.append([(q - (c[0] if hx else c[1])) * (d[0] if hx else d[1]) for q in cuts[1:-1]])
            # Every side takes half of each round corner, so that two sides meet in one line.
            R = .026
            start = R * (1. - math.sin(math.pi / 4.))
            count = max(2, round(long / step_u))
            us = [start + (long - 2. * start) * k / count for k in range(count + 1)]
            if lv == 0: us = sorted(set(us + [.0125, .019, .028, long - .0125, long - .019, long - .028]))

            def point(u, v, over_t=0.):
                edge_ = min(u, long - u)
                inset = base = R - math.sqrt(max(0., R * R - (R - edge_) ** 2)) if edge_ < R else 0.
                if lv < 2:
                    k = min(len(layout) - 1, max(0, int((v - layout[0]["y0"]) / (layout[0]["y1"] - layout[0]["y0"]))))
                    away = min([abs(u - j) for j in joints[k]] + [9.])
                    inset += .0070 * math.exp(-(away / .016) ** 2)
                    for layer in layout[1:]: inset += .0060 * math.exp(-((v - layer["y0"]) / .015) ** 2)
                    # Every carton fills its film differently.
                    col = sum(u > j for j in joints[k])
                    inset -= .0045 * (.5 + noise.noise(Vector((k * 3.7 + 1., col * 5.1, seed + c[0])))) * min(1., away / .07)
                    # The film was pulled round on a slant; where two turns overlap there are ridges.
                    line = v - .09 * (u / long) + (0., .02, .04, .06)[[q[0] for q in dock._faces()].index(side)]
                    ridge = noise.noise(Vector((u * 1.6, line * 46., seed)))
                    inset -= .0024 * max(0., ridge) ** 1.5 * 2.2 * (1. if lv == 0 else .5)
                    # Towards the rope it gathers in pleats.
                    down = max(0., 1. - (v - foot) / .090)
                    inset += down * (.0050 * math.sin(u * 190. + 3. * noise.noise(Vector((u * 9., seed, 2.)))) + .0060)
                    inset = base + (inset - base) * min(1., max(0., (edge_ - start) / .040)) ** .7
                y = v
                if over_t:
                    inset += dock.OVERWRAP * over_t + .006 * noise.noise(Vector((u * 14., seed, 7.))) * over_t * min(1., max(0., (edge_ - start - .05) / .04))
                    y = top - .012 + .016 * math.sin(min(1., over_t * 1.5) * math.pi / 2.) + .0035 * max(0., noise.noise(Vector((u * 22., 3., seed)))) * over_t
                # Turned in over the top the sides meet on the diagonal.
                turned_in = dock.OVERWRAP * over_t
                u = min(max(u, start + turned_in), long - start - turned_in)
                px, pz = c[0] + d[0] * u - n[0] * inset, c[1] + d[1] * u - n[1] * inset
                return Vector((-px, -pz, min(y, data["boundsMax"][1] - .0005)))

            grid = [[(mesh.verts.new(point(u, v)), dock._film_uv(variant, side, u / long, min(1., (v - low) / span))) for u in us] for v in rows_v]
            grid += [[(mesh.verts.new(point(u, top - .012, t)), dock._film_uv(variant, side, u / long, min(1., (top - .012 - low + (span - (top - .012 - low)) * t) / span))) for u in us] for t in over]
            out = Vector((-n[0], -n[1], .2))
            for a, b in zip(grid, grid[1:]):
                for i in range(len(us) - 1):
                    quad = (a[i], a[i + 1], b[i + 1], b[i])
                    f = mesh.faces.new([q[0] for q in quad])
                    for loop, q in zip(f.loops, quad): loop[uv].uv = q[1]
                    f.normal_update()
                    if f.normal.dot(out) < 0.: f.normal_flip()
        bmesh.ops.remove_doubles(mesh, verts=mesh.verts[:], dist=2e-4)
        tell(kit._new_object("film", mesh, FILM, "keep", "xz"), lods, wear=False)
        if lv < 2:
            # The rope: the last turns twisted tight round the foot of the stack, lying on the deck boards.
            hx, hz = dock.CART_X / 2. + pad + .001, dock.CART_Z / 2. + pad + .001
            loop_ = [Vector((x, y, 0.)) for x, y in rounded(2. * hx, 2. * hz, .030, (4, 1)[lv])]
            path = []
            for a, b in zip(loop_, loop_[1:] + loop_[:1]):
                m = max(1, int((b - a).length / (.045 if lv == 0 else .4)))
                path += [a.lerp(b, k / m) for k in range(m)]
            path = [Vector((p.x, p.y, deck + .0152 + .0022 * math.sin(k * 1.3) + .0012 * math.sin(k * .41))) for k, p in enumerate(path)]
            sides = (7, 4)[lv]
            mesh = bmesh.new()
            uv = mesh.loops.layers.uv.new("UVMap")
            u_tail = (dock.FILM_TAIL_X[0] + dock.FILM_TAIL_X[1]) / 2. / dock.FILM_TEX[0]
            rings = []
            for k, p in enumerate(path):
                d = (path[(k + 1) % len(path)] - path[k - 1]).normalized()
                out = Vector((d.y, -d.x, 0.))
                fat = 1. + .28 * math.sin(k * 2.1)
                rings.append([mesh.verts.new(p + out * (.0062 * fat * math.cos(a + k * .7)) + Vector((0., 0., .0092 * fat * math.sin(a + k * .7)))) for a in (2. * math.pi * q / sides for q in range(sides))])
            for k, (a, b) in enumerate(zip(rings, rings[1:] + rings[:1])):
                for i in range(sides):
                    f = mesh.faces.new((a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i]))
                    for j, l in enumerate(f.loops): l[uv].uv = (u_tail, .2 + .6 * (((k * 3 + i) * 7) % 11) / 11.)
            bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces[:])
            tell(kit._new_object("film rope", mesh, FILM, "keep", "xz"), lods, wear=False)
            # Where the roll ended a tail was torn off; it hangs at the corner.
            m, w = (12, 3)[lv], (4, 1)[lv]
            x0, y0, z0 = -(dock.CART_X / 2. + pad), dock.CART_Z / 2. - .070, layout[0]["y1"] - .02
            for way in (1, -1):
                mesh = bmesh.new()
                uv = mesh.loops.layers.uv.new("UVMap")
                rows = []
                for j in range(m + 1):
                    f_ = j / m
                    row = []
                    for i in range(w + 1):
                        q = i / w - .5
                        wide = .115 * (1. - .62 * f_ ** 1.4)
                        x = x0 - .0058 - .0016 * (1. - way) / 2. - .010 * f_ ** 2 * (1. + .6 * math.sin(f_ * 7.)) - .006 * math.cos(q * 9. + f_ * 5.) * f_
                        row.append((mesh.verts.new((max(x, -data["boundsMax"][0] + .001), y0 + q * wide + .020 * math.sin(f_ * 3.1), z0 - .290 * f_ - .012 * abs(q) * (j == m))), (u_tail, 1. - f_)))
                    rows.append(row)
                for a, b in zip(rows, rows[1:]):
                    for i in range(w):
                        quad = (a[i], a[i + 1], b[i + 1], b[i])
                        f = mesh.faces.new([q[0] for q in quad])
                        for l, q in zip(f.loops, quad): l[uv].uv = q[1]
                        f.normal_update()
                        if f.normal.x * way > 0.: f.normal_flip()
                tell(kit._new_object("film tail", mesh, FILM, "keep", "xz"), lods, wear=False)
        # The lids of the upper cartons, each with its two flaps and a strip of tape that was pressed on by hand.
        last = layout[-1]
        for i in range(3):
            for j in range(3):
                # Along the rim they end under the film that is turned in over them.
                x0, x1, y0, y1 = -last["xs"][i + 1] + (.0025, .026)[i == 2], -last["xs"][i] - (.0025, .026)[i == 0], -last["zs"][j + 1] + (.0025, .026)[j == 2], -last["zs"][j] - (.0025, .026)[j == 0]
                tilt = (dice.uniform(-.0016, 0.), dice.uniform(-.0016, 0.))
                ym, n = (y0 + y1) / 2., (6, 1, 1)[lv]
                plane = lambda u, v, o=0., x0=x0, y0=y0, x1=x1, y1=y1, tilt=tilt, ym=ym: Vector((u, v, top - .0012 + o + tilt[0] * (u - x0) / (x1 - x0) + tilt[1] * (v - y0) / (y1 - y0) - .0022 * max(0., 1. - abs(v - ym) / .05)))
                mesh = bmesh.new()
                for a, b in ((y0, ym - .0012), (ym + .0012, y1)):
                    vs = [a + (b - a) * k / n for k in range(n + 1)]
                    rows = [[mesh.verts.new(plane(u, v)) for u in (x0, x1)] for v in vs]
                    for p, q in zip(rows, rows[1:]): mesh.faces.new((p[0], p[1], q[1], q[0]))
                # Its sides go down into the dark between the cartons.
                rim = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
                for (ax, ay), (bx, by) in zip(rim, rim[1:] + rim[:1]):
                    f = mesh.faces.new([mesh.verts.new(p) for p in (plane(ax, ay, -.030), plane(bx, by, -.030), plane(bx, by), plane(ax, ay))])
                tell(kit._new_object("carton lid", mesh, CARD, "metres", "xz"), lods, wear=False)
                if lv < 2:
                    mesh = bmesh.new()
                    m = (8, 1)[lv]
                    rows = [[mesh.verts.new(plane(x0 + (x1 - x0) * k / m, ym + side * .0240 + .0008 * math.sin(k * 1.9 + i), .0006 + .0005 * math.sin(k * 2.7 + j))) for side in (-1., 0., 1.)] for k in range(m + 1)]
                    for p, q in zip(rows, rows[1:]):
                        for k in range(2): mesh.faces.new((p[k], q[k], q[k + 1], p[k + 1]))
                    tell(kit._new_object("tape", mesh, TAPE, "metres", "xz"), lods, wear=False)
    for key in ("lodDistances", "filmLayout", "budget", "structures", "minCeiling"):
        if key in data: kit.meta[key] = data[key]
    s.fits(kit, data)


def build_PalletLoad_Wrapped(kit): load(kit, "low")
def build_PalletLoad_Wrapped_High(kit): load(kit, "high")
