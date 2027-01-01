"""Two more seats for the Unreal build only: the stuffed pouf of the hall's piles, sewn from gores, and the corridor's dolly with eight folded
steel chairs, each a pair of bent tubes with a pressed seat and back, leaning on the rack and on one another.

Unity's sizes, collision, stands, heaps and distances stay (Tools/Blender/frontrooms_kit/assets/{pouf,run_chair_dolly}.py); the dolly is Unity's
but for its rack, which is one bent tube, and two bars for the chairs' feet.
Blender axes: z up, the origin on the floor; the chairs on the dolly lie in planes across x.
"""
import math

from mathutils import Euler, Matrix, Vector

import kitlib
import unreal_shapes as s
from unreal_seats_cloth import Skin, bolt, bowed, cord, even, pad, rough, solid, turned, use
from unreal_seats_stack import bent
from unreal_seats_waiting import steel
from unreal_shapes import tell
from unreal_wear import REACH, own, worn

MODELS = {"pouf": ("Kit_Pouf", "A"), "run_chair_dolly": ("Kit_ChairDolly8", "A")}
SMOOTH_ANGLE, REFINE = 46., False


def build_Pouf(kit):
    use(kit)
    data = s.dress(kit, "Kit_Pouf")
    cloth, black, gores = worn("Prop_FabricNavy"), worn("Prop_PlasticBlack"), 10
    lean = lambda p: Vector((p.x + .0040 * (p.z / .4) ** 2, p.y, p.z))
    for lv in (0, 1):
        lods, per = str(lv), (8, 3)[lv]
        n = gores * per

        def ring(r, z, puff, inner=REACH, outer=REACH, sag=0.):
            row = []
            for k in range(n):
                a, t = 2. * math.pi * k / n, (k % per) / per
                free = math.sin(math.pi * t) ** .6
                q = r + puff * (free - .5) + ((.0030 * rough(math.cos(a) * r, math.sin(a) * r + z, 9., 3.)) if lv == 0 else 0.)
                down = sag * (1. - free) + ((.0035 * rough(math.cos(a) * r * 1.5, math.sin(a) * r * 1.5, 7., 8.)) if lv == 0 and z > .35 else 0.)
                q *= 1.0200
                row.append((lean(Vector((q * math.cos(a), q * math.sin(a), (z - down) * 1.0110))), outer, min(inner, REACH if t else .0003)))
            return row

        # Sides: ten panels that bulge between their seams and have settled downwards.
        wall = ((.2240, .0200, .001, .0003), (.2330, .0300, .005, REACH), (.2380, .0620, .0130, REACH), (.2395, .1100, .0170, REACH), (.2390, .1650, .0180, REACH), (.2365, .2250, .0165, REACH), (.2340, .2820, .0125, REACH), (.2315, .3220, .0060, REACH), (.2290, .3400, .0010, .0003))
        lid = ((.2270, .3430, .0005, .0000, .0003), (.2180, .3570, .0015, .0020, REACH), (.1980, .3750, .0015, .0050, REACH), (.1650, .3905, .0010, .0075, REACH), (.1250, .3975, .0, .0090, REACH), (.0850, .3980, .0, .0095, REACH), (.0480, .3925, .0, .0085, REACH), (.0200, .3800, .0, .0030, .0010))
        if lv: wall, lid = wall[::2], (lid[0], lid[2], lid[4], lid[7])
        skin = Skin()
        rows = [[skin.point(p, o, i) for p, o, i in ring(r, z, puff, inner)] for r, z, puff, inner in wall]
        for a, b in zip(rows, rows[1:]): skin.band(a, b)
        skin.made(kit, "side", cloth, lods, number=own("pouf", 0))
        skin = Skin()
        rows = [[skin.point(p, o, i) for p, o, i in ring(r, z, puff, inner, REACH, sag)] for r, z, puff, sag, inner in lid]
        for a, b in zip(rows, rows[1:]): skin.band(a, b)
        skin.face(*rows[-1])
        skin.made(kit, "lid", cloth, lods, number=own("pouf", 1))
        m = (48, 16)[lv]
        for r, z in ((.2320, .3453), (.2305, .0202)):
            cord(kit, "cord", cloth, [lean(Vector((r * math.cos(a), r * math.sin(a), z + .0012 * rough(math.cos(a), math.sin(a), 3., z)))) for a in (2. * math.pi * k / m for k in range(m))], .0042, (5, 3)[lv], Vector((0., 0., 1.)), lods, own("pouf", 2))
        turned(kit, "button", cloth, [(.0178, .3810), (.0188, .3852), (.0163, .3892), (.0102, .3914), (0., .3922)], (16, 7)[lv], Matrix.Translation((.0036, 0., 0.)), lods, number=own("pouf", 3), wear=False, close=(False, True))
        turned(kit, "base", black, [(0., .0140), (.2140, .0140), (.2275, .0160), (.2285, .0218)], (36, 14)[lv], None, lods, wear=False, close=(False, False))
        for k in range(4):
            a = math.radians(45. + 90. * k)
            turned(kit, "glide", black, [(.0150, 0.), (.0175, .0015), (.0175, .0150)], (14, 7)[lv], Matrix.Translation((.1700 * math.cos(a), .1700 * math.sin(a), 0.)), lods, wear=False, close=(True, False))
    s.fits(kit, data)


# ---------------------------------------------------------------- folded chairs
DECK, TOP, PITCH, COUNT = .115, .9080, .052, 8


def pressed(kit, name, slot, place, plan, lv, lods, number, deep=.0055, bow=0.):
    """A pressed steel panel: its edge is rolled round, its middle lies deeper; both faces."""
    cells = (9, 4)[lv]
    line = even(bowed(*plan), 4 * cells)
    front = lambda u, v, w: place(u, v, w + bow * u * u)
    rear = lambda u, v, w: place(-u, v, -w + bow * u * u)
    rows = [(.0060, -.0060, None), (.0016, -.0050, None), (-.0002, -.0010, (.0006, REACH)), (.0010, .0034, (.0006, REACH)), (.0048, .0052, (.0010, REACH))] if lv == 0 else [(.0020, -.0050, None), (.0020, .0045, None)]
    pad(kit, name, slot, front, line, rows, ((.0110, .0140, .0165), ())[lv], lambda u, v, d: .0052 - deep * max(0., min(1., (d - .0060) / .0090)) + .0016 * min(1., d / .09), cells, lods, number=number, marks=lambda d: (.0010 if d < .0075 else REACH, .0010 if .012 < d < .017 else REACH))
    flip = even([(-p.x, p.y) for p in line[::-1]], 4 * cells)
    pad(kit, name, slot, rear, flip, [(.0060, .0052, (REACH, .0010))] if lv == 0 else [(.0020, .0050, None)], ((.0100, .0160), ())[lv], lambda u, v, d: .0050 - .0070 * max(0., min(1., (d - .0020) / .0100)) + deep * .8 * max(0., min(1., (d - .0100) / .0100)), cells, lods, number=number)


def build_ChairDolly8(kit):
    use(kit)
    data = s.dress(kit, "Kit_ChairDolly8")
    steel(kit, "run_chair_dolly", ("seat", "back panel", "back leg", "front leg", "foot", "rear brace", "front brace", "chair", "rack"))
    grey = "RunB_ChairGrey"
    for name, look in ((grey, ((.11, .12, .11), .5)), ("Prop_Rubber", ((.02, .02, .02), .85))): kitlib.register_slot(name, *look)
    for lv in (0, 1, 2):
        lods = str(lv)
        # Two flat bars that the feet stand on.
        for side in (-1, 1): tell(kit.box((.8000, .0620, .0040), (0., side * .1990, DECK - .0020), worn("Prop_SteelBlack"), bevel=.0008 if lv == 0 else 0., segments=1 if lv == 0 else 0, name="ledge"), lods, None, None, lv == 0)
        s.cable(kit, "rack", worn("Prop_SteelBlack"), bent((Vector((.4400, -.2300, DECK)), Vector((.4400, -.2300, .8350)), Vector((.4400, .2300, .8350)), Vector((.4400, .2300, DECK))), .0600, (6, 3, 1)[lv]), .0127, (12, 8, 4)[lv], lods)
        for k in range(COUNT):
            # They lean on the rack and on one another.
            x = -((COUNT - 1) * PITCH) / 2. + .1800 + k * PITCH
            turn = Euler((math.radians((.5, -.7, .2, .9, -.3, .6, -.8, .1)[k]), math.radians((2.3, 2.4, 2.4, 2.5, 2.5, 2.6, 2.6, 2.7)[k]), math.radians((.4, -.25, .55, .1, -.45, .3, -.15, .6)[k]))).to_matrix().to_4x4()
            M = Matrix.Translation((x, (.003, -.004, .001, .005, -.002, .004, -.005, .002)[k], DECK)) @ turn
            at = lambda a, b, c, M=M: M @ Vector((a, b, c))
            if lv == 2:
                for w, z0, z1 in ((.420, .590, .793), (.380, .200, .600)):
                    board(kit, grey, at, w, z0, z1, lods)
                for side in (-1, 1): s.cable(kit, "leg", grey, [at(.006, side * .196, .004), at(.006, side * .196, .780)], .0125, 4, lods)
                continue
            sides, steps = (8, 6)[lv], (4, 2)[lv]
            high = TOP - DECK
            s.cable(kit, "long tube", grey, bent((at(.012, -.2000, .006), at(.012, -.2000, high), at(.012, .2000, high), at(.012, .2000, .006)), .0480, steps), .0111, sides, lods)
            s.cable(kit, "short tube", grey, bent((at(-.012, -.1860, .006), at(-.012, -.1860, .640), at(-.012, .1860, .640), at(-.012, .1860, .006)), .0400, steps), .0111, sides, lods)
            for z, a, b in ((.1000, .012, .1990), (.1400, -.012, .1850)): s.cable(kit, "brace", grey, [at(a, -b, z), at(a, b, z)], .0072, (7, 5)[lv], lods)
            if lv == 0:
                for a, b in ((.012, .2000), (-.012, .1860)):
                    for side in (-1, 1):
                        foot = at(a, side * b, 0.)
                        turned(kit, "foot", "Prop_Rubber", [(.0105, .0005), (.0128, .0020), (.0128, .0240), (.0112, .0255)], 9, Matrix.Translation(foot), lods, wear=False, close=(True, False))
                # The pivots on either side, a rivet each.
                for side in (-1, 1): bolt(kit, "rivet", worn("Prop_SteelBlack"), at(.012, side * .2112, .5200), M.to_3x3() @ Vector((0., side, 0.)), .0062, lods, False, .0030)
            ends = k in (0, COUNT - 1)
            seat = lambda u, v, w, at=at: at(w - .0005, -u, .4200 + v)
            rest = lambda u, v, w, at=at: at(w + .0050, -u, .6780 + v)
            fine = 0 if lv == 0 and ends else 1
            pressed(kit, "seat pan", grey, seat, (.3460, .3340, .3780, (.040, .050, .050, .040), (.0040, .0020, .0020)), fine, lods, own("seat pan", k))
            pressed(kit, "back pan", grey, rest, (.3960, .3900, .1900, (.032, .034, .034, .032), (.0015, .0010, .0060)), fine, lods, own("back pan", k), .0040, .10)
    for part in kit.parts: part["fr_stands"] = True
    s.fits(kit, data)


def board(kit, slot, at, wide, low, high, lods):
    """A folded chair's seat or back from afar."""
    half = wide / 2.
    return solid(kit, "chair", slot, [[at(x, y, z) for x, y in ((-.008, -half), (.010, -half), (.010, half), (-.008, half))] for z in (low, high)], lods, wear=False)
