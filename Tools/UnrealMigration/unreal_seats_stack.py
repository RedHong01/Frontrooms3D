"""The stack chair of the training rooms for the Unreal build only, as sold by the thousand about 1985: two bends of 7/8 inch chrome tube on
either side, welded together; a moulded pan with a flat cushion; a back in a thin shell that stands off the posts on spacers; plugs in the
tubes' ends, cups on the feet, bumpers on the rails. One alone, and six on one another the way a janitor leaves them: none quite over the next.

Unity's sizes, collision and distances stay (Tools/Blender/frontrooms_kit/assets/structures_stack_chair*.py, _struct_l0.py).
Blender axes: a person sits facing -y, z up, the origin on the floor.
"""
import math

from mathutils import Euler, Matrix, Vector

import kitlib
import unreal_shapes as s
from unreal_computers import paper
from unreal_seats_cloth import bolt, bowed, crease, even, folds, pad, rough, towards, turned, use
from unreal_wear import REACH, TAG, own, worn

MODELS = {"structures_stack_chair": ("Kit_StackChair", "AB"), "structures_stack_chair_stack6": ("Kit_StackChair_Stack6", "A")}
SMOOTH_ANGLE, REFINE = 44., False
VARIANTS = {"Kit_StackChair": {"Kit_StackChair_Charcoal": {"Prop_FabricNavy_Worn": "Prop_FabricCharcoal_Worn"}, "Kit_StackChair_Teal": {"Prop_FabricNavy_Worn": "Prop_FabricTeal_Worn"}},
            "Kit_StackChair_Stack6": {"Kit_StackChair_Stack6_Charcoal": {"Prop_FabricNavy_Worn": "Prop_FabricCharcoal_Worn"}, "Kit_StackChair_Stack6_Teal": {"Prop_FabricNavy_Worn": "Prop_FabricTeal_Worn"}}}
TUBE, RAIL = .0111, .4180


def bent(points, radius, steps):
    """A line with round corners."""
    points = [Vector(p) for p in points]
    out = [points[0]]
    for a, c, b in zip(points, points[1:], points[2:]):
        u, v = (a - c).normalized(), (b - c).normalized()
        half = u.angle(v) / 2.
        reach, mid = radius / math.tan(half), c + (u + v).normalized() * radius / math.sin(half)
        p, q = c + u * reach - mid, c + v * reach - mid
        whole = p.angle(q)
        out += [mid + (p * math.sin((1. - t) * whole) + q * math.sin(t * whole)) / math.sin(whole) for t in (k / steps for k in range(steps + 1))]
    return out + [points[-1]]


def chair(kit, lv, lods, M=None, seed=0, below_=False, half=.236, tag=False):
    """One chair. lv: how fine; M: where it stands; below_: another one lies on it, so little of its cushion is seen."""
    M = M or Matrix()
    black, cloth, chrome = worn("Prop_PlasticBlack"), worn("Prop_FabricNavy"), "Prop_Chrome"
    R = M.to_3x3()
    at = lambda *p: M @ Vector(p)
    full = lv == 0 and not below_
    sides, steps = (12 if full else 9, 8, 5)[lv], (6 if full else 4, 3, 1)[lv]
    num = lambda what, k=0: own(what, 20 * seed + k)
    # Where another chair lies on top, the rails are drawn in behind: its legs pass outside them.
    rail = lambda y: half - (.0225 if below_ else 0.) * max(0., (y + .2060) / .4110)
    for sign in (-1, 1):
        x = sign * half
        rear = bent((at(x, .2500, .0120), at(x, .2020, .4300), at(x, .2520, .7950)), .090, steps)
        fore = bent((at(x, -.2360, .0120), at(x, -.2060, RAIL), at(sign * rail(.2050), .2050 if below_ else .1930, RAIL)), .045, steps)
        for name, line in (("rear leg", rear), ("front leg", fore)): s.cable(kit, name, chrome, line, TUBE, sides, lods)
        way = (rear[-1] - rear[-2]).normalized()
        if lv < 2: turned(kit, "tube plug", black, ([(TUBE - .0006, -.0004), (.0119, .0004), (.0119, .0022), (.0098, .0050), (0., .0058)] if full else [(.0119, 0.), (.0098, .0050), (0., .0058)]), 12 if full else 8, towards(rear[-1], way), lods, number=num("plug", sign), wear=False, close=(False, True))
        if full:
            # Where the rail meets the post: the weld's collar.
            turned(kit, "weld", chrome, [(TUBE - .0002, -.0062), (.0121, -.0030), (.0134, .0004), (.0140, .0030), (.0128, .0048), (.0095, .0062)], 12, towards(at(x, .1915, RAIL), R @ Vector((0., 1., 0.))), lods, wear=False, close=(False, True))
            for y in (-.1180, .1070):
                a = at(x, y, RAIL + TUBE - .0016)
                s.block(kit, "stack bumper", black, lambda u, v, w=0., a=a: a + R @ Vector((u, v, w)), (.0150, .0340, .0062), radius=.0050, edge=.0016, lv=1, lods=lods)
        if lv < 2:
            for k, gy in enumerate((.2500, -.2360)):
                cup = [(.0088, .0), (.0116, .0010), (.0125, .0034), (.0125, .0190), (.0119, .0206), (TUBE, .0210)] if full else [(.0110, 0.), (.0125, .0030), (.0123, .0205)] if lv == 0 or not below_ else [(.0125, 0.), (.0125, .0205)]
                turned(kit, "foot cup", black, cup, 14 if full else 8 if lv == 0 or not below_ else 6, towards(at(x, gy, 0.), R @ Vector((0., 0., 1.))), lods, number=num("cup", 2 * k + (sign > 0)), wear=False, close=(True, False))
    for y in (-.1680, .1780):
        s.cable(kit, "cross rail", chrome, [at(-rail(y) + .004, y, RAIL - .0040), at(rail(y) - .004, y, RAIL - .0040)], .0095, (10, 7, 4)[lv], lods)
        if lv == 0 and not below_:
            for x in (-.1350, .1350): bolt(kit, "pan screw", chrome, at(x, y, RAIL - .0132), R @ Vector((0., 0., -1.)), .0052, lods)
    # The pan: thin, with a turned-up rim and a pressed ring below.
    down = lambda u, v, w: at(-u, v + -.0110, -w)
    cells = (11, 6, 2)[lv] if not below_ else (8, 5, 2)[lv]
    plan = bowed(.4140, .3980, .3900, (.058, .066, .066, .058), (.0120, .0030, .0040))
    ground = even(plan, 4 * cells)
    lip = [(.0120, -.4440, None), (.0040, -.4490, None), (.0002, -.4486, (.0006, REACH)), (-.0004, -.4430, None), (.0040, -.4330, None), (.0140, -.4262, None), (.0260, -.4240, None)]
    if lv == 0 and not below_: pad(kit, "pan", black, down, ground, lip, (.012, .015, .024, .027), lambda u, v, d: -.4236 + (.0016 if .0135 < d < .0255 else 0.), cells, lods, number=num("pan"), marks=lambda d: (REACH, REACH if d < .013 or d > .026 else .001))
    else: pad(kit, "pan", black, down, ground, [lip[1], lip[3], lip[5]] if lv < 2 else [lip[1], lip[5]], (), lambda u, v, d: -.4240, cells, lods, number=num("pan"))
    # The cushion: cloth drawn over foam and tacked below, flat where people sat.
    up = lambda u, v, w: at(u, v - .0120, w)
    cells = (13, 6, 3)[lv] if not below_ else (7, 4, 2)[lv]
    plan = bowed(.4360, .4180, .4140, (.072, .078, .078, .072), (.0150, .0050, .0030))
    lines = folds(300 + seed, 5, (-.13, -.12, .13, .13), (.10, .20), (.017, .024), (.0024, .0044), (55., 125.)) + folds(330 + seed, 3, (-.16, -.17, .16, -.08), (.08, .16), (.016, .022), (.0018, .0036), (-20., 20.)) if lv == 0 and not below_ else []
    sat = .0085 + .0045 * (seed % 3)

    def height(u, v, d):
        w = .4700 + .0155 * (1. - (1. - min(d / .070, 1.)) ** 2.4)
        for x in (-.075, .075): w -= sat * .7 * math.exp(-((u - x) / .070) ** 2 - ((v - .020) / .110) ** 2)
        return w + (.0022 * rough(u, v, 9., 5. + seed) * min(1., d / .04) - crease(u, v, lines) * min(1., d / .03) if lv == 0 else 0.)

    side = [(.0110, .4400, (REACH, 0.)), (.0030, .4455, (REACH, .0020)), (-.0022, .4540, None), (-.0026, .4620, None), (.0010, .4690, None)] if lv == 0 else [(.0050, .4440, (REACH, 0.)), (-.0026, .4580, None), (.0010, .4690, None)]
    drop = lambda u, v, w: up(u, v, w - .0130 * max(0., (-v - .115) / .10) ** 2 * max(0., min(1., (w - .440) / .030)))
    pad(kit, "seat cushion", cloth, drop, even(plan, 4 * cells), side, ((.0065, .0170, .0340) if not below_ else (.0070, .0220), (.0100,), ())[lv], height, cells, lods, number=num("cushion"), pucker=.0010 if lv == 0 and not below_ else 0., seed=seed + 1.)
    # The back: a shell that is bent a little, on spacers in front of the posts, with a thin pad.
    tilt = math.radians(11.)
    ca, sa = math.cos(tilt), math.sin(tilt)
    flat = lambda u, v, w=0.: at(u, .2180 + v * sa - w * ca, .6560 + v * ca + w * sa)
    place = lambda u, v, w: flat(u, v, w + .30 * u * u)
    behind = lambda u, v, w: place(-u, v, -w)
    cells = (13, 6, 2)[lv] if not below_ else (7, 5, 2)[lv]
    line = even(bowed(2. * half - .0360, 2. * half - .0300, .2420, (.050, .060, .060, .050), (.0030, .0020, .0070)), 4 * cells)
    rim = [(.0300, -.0055, None), (.0060, -.0060, None), (.0006, -.0066, (.0006, REACH)), (-.0008, -.0030, None), (.0008, .0012, None), (.0050, .0034, None)]
    if full: pad(kit, "back shell", black, behind, line, rim, (.0140, .0155, .0180), lambda u, v, d: .0038 + .0010 * min(1., d / .05) - (.0012 if d > .0150 else 0.), cells, lods, number=num("shell"), marks=lambda d: (.0009 if .012 < d < .0150 else REACH, .0008 if .0150 <= d < .020 else REACH))
    else: pad(kit, "back shell", black, behind, line, [rim[0], rim[1], rim[2], rim[5]], (.0140,) if lv == 0 else (), lambda u, v, d: .0038, cells, lods, number=num("shell"))
    lines = folds(360 + seed, 4, (-.14, -.06, .14, .06), (.10, .20), (.014, .020), (.0014, .0032), (-18., 18.)) if lv == 0 and not below_ else []
    pad(kit, "back pad", cloth, place, even(bowed(2. * half - .0460, 2. * half - .0400, .2320, (.046, .056, .056, .046), (.0030, .0020, .0070)), 4 * cells),
        [(.0040, .0030, (REACH, 0.)), (-.0004, .0090, (REACH, .0020)), (.0004, .0150, None)] if lv == 0 else [(.0020, .0040, (REACH, 0.)), (.0004, .0150, None)], ((.0060, .0160, .0320) if not below_ else (.0080, .0250), (.0100,), ())[lv],
        lambda u, v, d: .0155 + .0100 * (1. - (1. - min(d / .050, 1.)) ** 2.4) - .0030 * math.exp(-(u / .10) ** 2 - (v / .07) ** 2) + (.0018 * rough(u, v, 10., 15. + seed) * min(1., d / .04) - crease(u, v, lines) * min(1., d / .03) if lv == 0 else 0.), cells, lods, number=num("cushion", 1), pucker=.0010 if lv == 0 and not below_ else 0., seed=seed + 7.)
    if lv < 2:
        for sign in (-1, 1):
            for z in (.5980, .7180):
                # Spacer, and the screw that goes through the post.
                v = (z - .6560) / ca
                y = .2020 + (z - .4300) * (.0500 / .3650)
                x = sign * half
                end = flat(sign * (half - .0375), v, .30 * (half - .0375) ** 2 - .0040)
                here = at(x, y - .0040, z)
                n = (here - end).normalized()
                turned(kit, "spacer", black, [(.0092, 0.), (.0092, (here - end).length - .006)], (9, 5)[lv], towards(end, n), lods, number=num("plug", 4), wear=False, close=(False, False))
                if full: bolt(kit, "back screw", chrome, here + n * .0100, n, .0046, lods, False, .0024)
    if lv == 0 and tag:
        paper(kit, "chair tag", lambda u, v, w=0.: down(u, v, -.4236 + w), (.090, .100), (.034, .013), 0., worn("Prop_PlasticWhite"), lods, 1, TAG, num("tag"))


def start(kit, base):
    use(kit)
    kitlib.register_slot("Prop_Chrome", (.8, .8, .8), .12)
    for name in ("Prop_FabricCharcoal", "Prop_FabricTeal"): worn(name)
    return s.dress(kit, base)


def stop(kit, data):
    for part in kit.parts:
        if "cushion" not in part.name and "pad" not in part.name: part["fr_stands"] = True
    s.fits(kit, data)


def one(kit, form):
    data = start(kit, "Kit_StackChair")
    for lv in (0, 1, 2): chair(kit, lv, str(lv), seed="AB".index(form), tag=True)
    stop(kit, data)


def six(kit):
    """Each lies 85 mm above and 30 mm in front of the one below, more or less: its front legs pass in front of the other's."""
    data = start(kit, "Kit_StackChair_Stack6")
    shifts = ((0., 0., 0.), (.0026, .0030, .55), (-.0030, -.0020, -.40), (.0012, .0040, .85), (-.0024, .0010, -.65), (.0030, .0024, .35))
    for lv in (0, 1, 2):
        for k, (x, y, yaw) in enumerate(shifts):
            M = Matrix.Translation((x, .0300 * (5 - k) + y, .0850 * k - (.0012 if k else 0.))) @ Euler((math.radians(.12 * (k % 3 - 1)), 0., math.radians(yaw))).to_matrix().to_4x4()
            chair(kit, lv, str(lv), M, seed=k, below_=k < 5, half=.2335)
    stop(kit, data)


def build_StackChair(kit): one(kit, "A")
def build_StackChair__B(kit): one(kit, "B")
def build_StackChair_Stack6(kit): six(kit)
