"""The office swivel chair for the Unreal build only, as American offices bought it between 1985 and 1993: a thin cushion with a sewn cord on a
moulded pan, a back in a hard shell on a bar of flat steel, a pressed steel plate with a spring box below the seat, a gas lift in a cover of three
tubes, and a nylon star that is hollow below, on twin wheels.

Unity's sizes, collision, anchors, stands and heaps stay (Tools/Blender/frontrooms_kit/assets/task_chair*.py). Three forms: as the maker set it;
the back lower and leaning, the seat sat flat, the plastic grey; the back leaning forward, the seat sat down on one side
and mended with tape, the lever's grip gone.

Blender axes: a person sits facing -y, the user's right hand is on -x, the origin on the floor.
"""
import math

from mathutils import Matrix, Vector

import kitlib
import unreal_shapes as s
from unreal_computers import paper
from unreal_seats_cloth import (Skin, bolt, bowed, cord, crease, even, folds, from_rim, inward, mend, pad, rough, solid, strip, towards, turned, use)
from unreal_wear import REACH, TAG, TOUCHED, own, worn

MODELS = {"task_chair": ("Kit_TaskChair", "ABC"), "task_chair_armed": ("Kit_TaskChair_Armed", "A"), "task_chair_charcoal": ("Kit_TaskChair_Charcoal", "A")}
SMOOTH_ANGLE, REFINE = 42., False
VARIANTS = {"Kit_TaskChair": {"Kit_TaskChair_Navy": {"Prop_FabricCubicle_Worn": "Prop_FabricNavy_Worn"}}}

SEAT_Y = -.03
# lower: how far the back hangs below its highest stop; lean: degrees; sat: how deep the seat is; one: how far to one side; yaw: of the wheels
FORMS = {"A": dict(lower=0., lean=10., sat=.010, one=0., yaw=(25., 150., 80., 300., 205.), seed=1),
         "B": dict(lower=.046, lean=13.,  sat=.0175, one=.02, yaw=(140., 165., 255., 284., 330.), seed=2),
         "C": dict(lower=.020, lean=6., sat=.0140, one=-.085, yaw=(70., 128., 170., 306., 120.), seed=3)}


def fillet(a, corner, b, radius, steps):
    a, c, b = Vector(a), Vector(corner), Vector(b)
    u, v = (a - c).normalized(), (b - c).normalized()
    half = u.angle(v) / 2.
    reach, mid = radius / math.tan(half), c + (u + v).normalized() * radius / math.sin(half)
    p, q = c + u * reach - mid, c + v * reach - mid
    return [a] + [mid + (p * math.sin((1. - t) * p.angle(q)) + q * math.sin(t * p.angle(q))) / math.sin(p.angle(q)) for t in (k / steps for k in range(steps + 1))] + [b]


def star(kit, lv, lods, yaws):
    """Five hollow arms on a hub, and the wheels."""
    black = worn("Prop_PlasticBlack")
    n = (24, 12, 8)[lv]
    turned(kit, "hub", black, [(.030, .084), (.046, .086), (.0485, .090), (.0485, .140), (.0465, .147), (.0405, .1505), (.0400, .1545), (.0385, .156), (.030, .156)] if lv < 2 else [(.048, .088), (.048, .146), (.036, .156)], n, lods=lods, wear=lv == 0)
    if lv == 0: turned(kit, "hub clip", "Prop_Chrome", [(0., .080), (.011, .080), (.013, .0815), (.013, .086)], 16, lods=lods, wear=False, close=(True, False))
    stations = (((.030, .066, .1490, .050), (.052, .0600, .1475, .0490), (.085, .0505, .1430, .0450), (.140, .0440, .1330, .0390), (.205, .0400, .1200, .0330), (.262, .0375, .1075, .0280), (.297, .0360, .0985, .0250), (.309, .0310, .0950, .0225), (.3165, .0220, .0918, .0190), (.3200, .0100, .0885, .0110)),
                ((.030, .064, .1490, .050), (.085, .0505, .1430, .0450), (.205, .0400, .1200, .0330), (.297, .0360, .0985, .0250), (.3165, .0220, .0915, .0180)),
                ((.030, .060, .1490, .050), (.314, .0300, .0930, .0230)))[lv]
    for k in range(5):
        th = math.radians(36. + 72. * k)
        out, across = Vector((math.sin(th), -math.cos(th), 0.)), Vector((math.cos(th), math.sin(th), 0.))
        rings = []
        for r, w, high, deep in stations:
            h, low = w / 2., high - deep
            if lv == 0:
                wall, hollow = min(.0034, h * .25), low + (min(.017, deep * .55) if r < .28 else .0004)
                around = [(-h, low), (-h * .975, low + deep * .55), (-h * .90, high - .0078), (-h * .74, high - .0032), (-h * .40, high - .0006), (0., high), (h * .40, high - .0006), (h * .74, high - .0032), (h * .90, high - .0078), (h * .975, low + deep * .55), (h, low),
                          (h - wall, low), (h - wall * 1.4, hollow), (-h + wall * 1.4, hollow), (-h + wall, low)]
            elif lv == 1: around = [(-h, low), (-h * .95, high - .0085), (-h * .55, high - .0012), (h * .55, high - .0012), (h * .95, high - .0085), (h, low)]
            else: around = [(-h, low), (-h * .8, high), (h * .8, high), (h, low)]
            rings.append([out * r + across * a + Vector((0., 0., z)) for a, z in around])
        solid(kit, "arm", black, rings, lods, wear=False)
        if lv == 0:
            # Ribs cross in the hollow, as the mould needs them.
            for r0, r1 in ((.062, .132), (.132, .204), (.204, .274)):
                half = lambda r: .0205 - .020 * (r - .06) / .9 * .8
                low = lambda r: .099 - .024 * (r - .06) / .2
                for way in (-1, 1):
                    a, b = out * r0 - across * way * half(r0), out * r1 + across * way * half(r1)
                    d = (b - a).normalized().cross(Vector((0., 0., 1.))) * .0010
                    solid(kit, "rib", black, [[a + d + Vector((0, 0, low(r0) + .004)), a + d + Vector((0, 0, low(r0) + .020)), a - d + Vector((0, 0, low(r0) + .020)), a - d + Vector((0, 0, low(r0) + .004))],
                                              [b + d + Vector((0, 0, low(r1) + .004)), b + d + Vector((0, 0, low(r1) + .020)), b - d + Vector((0, 0, low(r1) + .020)), b - d + Vector((0, 0, low(r1) + .004))]], lods, wear=False)
        caster(kit, lv, lods, out * .298, math.radians(yaws[k]), k)


def caster(kit, lv, lods, at, yaw, k):
    black = worn("Prop_PlasticBlack")
    trail, axle = Vector((-math.sin(yaw), math.cos(yaw), 0.)), Vector((math.cos(yaw), math.sin(yaw), 0.))
    mid = at + trail * .022 + Vector((0., 0., .0252))
    if lv == 2:
        solid(kit, "wheels", black, [[mid + axle * a + trail * .0245 * math.cos(t) + Vector((0., 0., .0245 * math.sin(t) * (2.1 if math.sin(t) > 0. else 1.))) for t in (math.pi * j / 3. for j in range(6))] for a in (-.027, .027)], lods, wear=False)
        return
    turned(kit, "stem", "Prop_Chrome", [(.0054, .050), (.0054, .084)], (8, 4)[lv], Matrix.Translation(at), lods, wear=False, close=(False, False))
    if lv == 0: turned(kit, "stem ring", black, [(.0112, .0585), (.0118, .0645), (.0095, .0690)], 10, Matrix.Translation(at), lods, wear=False, close=(True, True))
    # The body stands between the wheels and reaches over them: a fender with a nose round the stem.
    body = ((-.0135, .0615), (-.0085, .0655), (.0100, .0655), (.0260, .0610), (.0390, .0520), (.0470, .0390), (.0485, .0270), (.0440, .0265), (.0350, .0330), (.0220, .0120), (.0040, .0125), (-.0030, .0300), (-.0125, .0440))
    if lv == 1: body = body[::2]
    wide = [.0070] * len(body)
    for j in range(len(body)):
        if body[j][1] > .050 and -.01 < body[j][0] < .03: wide[j] = .0105
    ring = lambda sign, more: [at + trail * ((t - .018) * more + .018) + axle * sign * w + Vector((0., 0., (z - .040) * more + .040)) for (t, z), w in zip(body, wide)]
    if lv == 0:
        widest = [ring(-1, 1.), ring(1, 1.)]
        solid(kit, "fork", black, [[p - axle * .0011 for p in ring(-1, .955)], widest[0], widest[1], [p + axle * .0011 for p in ring(1, .955)]], lods, wear=False)
    else: solid(kit, "fork", black, [ring(-1, 1.), ring(1, 1.)], lods, wear=False)
    n = (14, 8)[lv]
    # A wheel: a flat tread with a round shoulder, a domed cheek, a ring, and the plug on the axle.
    cheek = [(.0236, .0), (.0250, .0014), (.0250, .0082), (.0232, .0108), (.0188, .0122), (.0176, .0110), (.0085, .0138), (.0070, .0128), (0., .0142)]
    if lv == 1: cheek = [(.0236, .0), (.0250, .0014), (.0250, .0080), (.0215, .0116), (0., .0146)]
    for sign in (-1, 1):
        turned(kit, "wheel", black, cheek, n, towards(mid + axle * sign * .0092, axle * sign, trail), lods, number=own("wheel", k * 2 + (sign > 0)), wear=False, close=(True, True))


def lift(kit, lv, lods):
    """The gas spring in its cover of three tubes."""
    black, n = worn("Prop_PlasticBlack"), (18, 11, 8)[lv]
    tube = lambda r, a, b: [(r - .0012, a), (r, a + .0012), (r, b - .0052), (r + .0011, b - .0046), (r + .0011, b - .0010), (r, b), (r - .0030, b + .0002)]
    if lv == 2:
        turned(kit, "cover", black, [(.0335, .152), (.0300, .300)], n, lods=lods, wear=False, close=(False, True))
        return
    for r, a, b in ((.0335, .150, .2130), (.0292, .206, .2560), (.0250, .250, .2930)): turned(kit, "cover", black, tube(r, a, b), n, lods=lods, wear=False, close=(False, False))
    turned(kit, "piston", "Prop_Chrome", [(.0140, .285), (.0140, .322)], n, lods=lods, wear=False, close=(False, False))


def spring_box(kit, lv, lods, form):
    """The plate below the seat, the box with the spring, the lever and the knobs."""
    steel, black = worn("Prop_SteelBlack"), worn("Prop_PlasticBlack")
    n = (24, 12, 6)[lv]
    box = lambda hw, hd, r, z, y=0.: [Vector((u, v + y, z)) for u, v in s.rounded(2. * hw, 2. * hd, r, (5, 2, 1)[lv])]
    if lv == 2:
        solid(kit, "spring box", steel, [box(.064, .100, .012, .358), box(.050, .080, .010, .318)], lods, wear=False)
        return
    solid(kit, "spring box", steel, [box(.0720, .1060, .012, .3545), box(.0720, .1060, .012, .3520), box(.0640, .0980, .013, .3500), box(.0590, .0930, .014, .3270), box(.0565, .0905, .014, .3225), box(.0510, .0850, .013, .3200)], lods, wear=False)
    # A plate with four ears; each ear has its bolt.
    ears = []
    for sx, sy, waist in ((1, -1, (.083, 0.)), (1, 1, (0., .103)), (-1, 1, (-.083, 0.)), (-1, -1, (0., -.103))):
        around = [(.104 * sx, .066 * sy), (.104 * sx, .088 * sy), (.096 * sx, .098 * sy), (.072 * sx, .098 * sy)]
        ears += (around if sx * sy > 0 else around[::-1]) + [waist]
    solid(kit, "plate", steel, [[Vector((u, v - .005, z)) for u, v in ears] for z in (.3546, .3580)], lods, wear=lv == 0)
    for sx in (-1, 1):
        for sy in (-1, 1):
            if lv == 0: bolt(kit, "plate bolt", "Prop_Chrome", (.090 * sx, .082 * sy - .005, .3547), (0., 0., -1.), .0052, lods)
    turned(kit, "socket", steel, [(.0200, .3030), (.0232, .3030), (.0245, .3045), (.0285, .3200), (.0300, .3230)], n, lods=lods, wear=False, close=(True, False))
    # The bar's guide at the back, its bolt, and the knob that holds the angle.
    solid(kit, "guide", steel, [[Vector((u, y, z)) for u, z in s.rounded(.064, .0250, .0045, (3, 1)[lv], (0., .3430))] for y in (.080, .128)], lods, wear=lv == 0)
    turned(kit, "angle knob", black, [(.0125, .3310), (.0135, .3180), (.0220, .3165), (.0262, .3140, 1), (.0268, .3115, 1), (.0262, .2985, 1), (.0240, .2955, 1), (.0200, .2940), (.0188, .2950), (0., .2955)][::-1], (24, 10)[lv], Matrix.Translation((0., .104, 0.)), lods, TOUCHED, lobes=12, deep=.0030, wear=False)
    # The spring's own knob in front.
    turned(kit, "spring knob", black, [(0., .2920), (.0125, .2920), (.0150, .2932), (.0178, .2955, 1), (.0184, .2975, 1), (.0184, .3120, 1), (.0168, .3140, 1), (.0110, .3150), (.0100, .3215)], (24, 8)[lv], Matrix.Translation((0., -.062, 0.)), lods, TOUCHED, lobes=8, deep=.0026, wear=False, close=(True, False))
    lift_ = {"A": 0., "B": .006, "C": -.005}[form]
    rod = s.curve([(-.045, -.020, .336), (-.090, -.028, .333), (-.150, -.066, .3165 + lift_ * .4), (-.205, -.116, .2960 + lift_), (-.236, -.140, .2880 + lift_)], (5, 2)[lv])
    s.cable(kit, "lever", "Prop_Chrome", rod, .0036, (8, 5)[lv], lods)
    if form != "C" or lv:
        a, b = Vector((-.222, -.129, .2920 + lift_)), Vector((-.272, -.166, .2790 + lift_))
        ahead = (b - a).normalized()
        flat = ahead.cross(Vector((0., 0., 1.))).normalized()
        up = flat.cross(ahead)
        rows = []
        for t, w, h in ((0., .0052, .0052), (.10, .0064, .0062), (.34, .0098, .0052), (.62, .0125, .0042), (.88, .0118, .0040), (.97, .0090, .0034), (1., .0060, .0022)):
            rows.append([a.lerp(b, t) + flat * w * math.cos(q) + up * h * math.sin(q) for q in (2. * math.pi * j / (14, 6)[lv] for j in range((14, 6)[lv]))])
        solid(kit, "lever grip", black, rows, lods, TOUCHED, wear=False)
    else:
        # The grip is gone, and the rod ends in its bend.
        s.cable(kit, "lever end", "Prop_Chrome", [rod[-1], rod[-1] + (rod[-1] - rod[-2]).normalized() * .016], .0036, 8, lods)


def seat(kit, lv, lods, form, cloth, arms=False):
    f, black = FORMS[form], worn("Prop_PlasticBlack")
    cells = (16, 8, 4)[lv]
    line = even(bowed(.470, .424, .452, (.088, .108, .108, .088), (.010, .007, .007)), 4 * cells)
    roll = lambda v: .016 * max(0., (-v - .125) / .11) ** 2
    drop = lambda u, v, w: roll(v) * max(0., min(1., (w - .386) / .03))
    place = lambda u, v, w: Vector((u, v + SEAT_Y, w - drop(u, v, w)))
    below = lambda u, v, w: Vector((-u, v + SEAT_Y, -w - .55 * roll(v) * max(0., min(1., (-w - .358) / .03))))
    # The pan: a lip round the cushion, which also closes it below, a round edge, a flat bottom with a pressed ring.
    lip = [(.0300, -.3800, None), (.010, -.3800, None), (.0040, -.3884, None), (.0000, -.3878, (.0006, REACH)), (-.0008, -.3790, None), (.0035, -.3680, None), (.0120, -.3612, None), (.0200, -.3592, None)]
    flat = lambda u, v, d: -.3586 + (.0016 if .017 < d < .024 else 0.)
    rim = even(bowed(.470, .424, .452, (.088, .108, .108, .088), (.010, .007, .007)), 4 * 11) if lv == 0 else line
    if lv == 0: pad(kit, "pan", black, below, rim, lip, (.0155, .0185, .0235, .0265), flat, 11, lods, marks=lambda d: (REACH, REACH if d < .015 or d > .025 else .001))
    else: pad(kit, "pan", black, below, line, [lip[0], lip[1], lip[3], lip[4], lip[-1]] if lv == 1 else [lip[0], lip[2], lip[4], lip[-1]], (), flat, cells, lods)
    wrinkles = folds(f["seed"], 7, (-.15, -.12, .15, .15), (.10, .22), (.014, .024), (.0026, .0050), lean=(55., 125.)) + folds(f["seed"] + 20, 4, (-.17, -.17, .17, -.09), (.10, .20), (.013, .018), (.0020, .0040), lean=(-25., 25.)) + folds(f["seed"] + 40, 4, (-.18, -.18, .18, .18), (.08, .14), (.012, .018), (.0016, .0034))
    sat, one = f["sat"], f["one"]

    def height(u, v, d):
        w = .4300 + .0235 * (1. - (1. - min(d / .085, 1.)) ** 2.7)
        for x in (-.082, .082): w -= sat * (1. + one * 5. * math.copysign(1., x)) * .62 * math.exp(-((u - x) / .075) ** 2 - ((v - .035) / .120) ** 2)
        w -= sat * .50 * math.exp(-(u / .15) ** 2 - ((v - .03) / .15) ** 2)
        if lv < 2: w += .0026 * rough(u, v, 9., f["seed"]) * min(1., d / .05) - crease(u, v, wrinkles) * (1., .6)[lv]
        return w

    side = [(.0085, .3800, (REACH, 0.)), (.0030, .3872, (REACH, .0015)), (-.0022, .3950, None), (-.0042, .4080, None), (-.0038, .4200, None), (-.0012, .4278, (REACH, .0022)), (.0014, .4298, (REACH, 0.))]
    if lv: side = [side[0], side[3], side[-1]]
    bulge = (lambda t, p: .0012 * rough(p.x, p.y, 21., f["seed"])) if lv == 0 else None
    pad(kit, "cushion", cloth, place, line, side, ((.0045, .0115, .024, .044), (.012, .034), ())[lv], height, cells, lods, number=own("cushion", 0), sides=bulge, pucker=(.0017, 0., 0.)[lv], seed=f["seed"])
    if lv < 2: cord(kit, "seat cord", cloth, [place(p.x, p.y, .4308 + (.0008 * rough(p.x, p.y, 30.) if lv == 0 else 0.)) for p in inward(line, -.0006)], .0034, (4, 3)[lv], Vector((0., 0., 1.)), lods, own("cushion", 1))
    if form == "C" and lv < 2: mend(kit, place, height, line, .4300, -.0950, .0460, lv, lods, own("tape", 1), .0060)
    if lv == 0:
        # The maker's tag below.
        paper(kit, "seat tag", (lambda u, v, w=0.: below(u, v, -.3586 + w)), (.050, .165) if arms else (.150, .120), (.034, .013), 90., worn("Prop_PlasticWhite"), lods, 1, TAG, own("seat tag", form == "B"))


def back(kit, lv, lods, form, cloth, top_z):
    f, black, steel = FORMS[form], worn("Prop_PlasticBlack"), worn("Prop_SteelBlack")
    cells = (15, 8, 4)[lv]
    lean = math.radians(f["lean"])
    sa, ca = math.sin(lean), math.cos(lean)
    mid_y, mid_z = .292 - (.005 if form == "B" else 0.), top_z - .210 * math.cos(math.radians(10.)) - .005 - f["lower"]
    flat = lambda u, v, w: Vector((u, mid_y + v * sa - w * ca, mid_z + v * ca + w * sa))
    place = lambda u, v, w: flat(u, v, w + .62 * u * u)
    behind = lambda u, v, w: place(-u, v, -w)
    line = even(bowed(.366, .410, .392, (.105, .086, .086, .105), (.010, .008, .012)), 4 * cells)
    dome = lambda u, v, d: .0265 + .0105 * (1. - (1. - min(d / .13, 1.)) ** 2)
    # Its middle lies three millimetres deep behind a round rim, which is where a wall or a desk rubs it.
    groove = lambda u, v, d: dome(u, v, d) - .0030 * max(0., min(1., (d - .0120) / .0020))
    worn_rim = lambda d: (.0008 if .010 < d < .0125 else REACH, .0006 if .0135 < d < .0165 else REACH)
    lip = [(.0100, .0040, None), (.0040, -.0040, None), (.0005, -.0046, (.0006, REACH)), (-.0016, -.0026, (.0006, REACH)), (-.0020, .0060, None), (.0008, .0150, None), (.0072, .0225, None), (.0165, .0265, None)]
    if lv == 0: pad(kit, "shell", black, behind, line, lip, (.0105, .0120, .0140, .0165, .040), groove, cells, lods, marks=worn_rim)
    else: pad(kit, "shell", black, behind, line, [lip[0], lip[2], lip[4], lip[6]] if lv == 1 else [lip[1], lip[4], lip[-1]], ((.0120, .0140), ())[lv - 1], groove if lv == 1 else dome, cells, lods)
    wrinkles = folds(f["seed"] + 60, 6, (-.13, -.14, .13, .05), (.10, .22), (.013, .022), (.0024, .0046), lean=(-20., 20.)) + folds(f["seed"] + 80, 4, (-.14, -.16, .14, .16), (.08, .14), (.012, .018), (.0016, .0034))

    def height(u, v, d):
        w = .0220 + .0215 * (1. - (1. - min(d / .075, 1.)) ** 2.6)
        w += .0125 * math.exp(-((v + .070) / .085) ** 2) * min(1., d / .06)
        w -= f["sat"] * .55 * math.exp(-(u / .11) ** 2 - ((v - .035) / .09) ** 2)
        if lv < 2: w += .0022 * rough(u, v, 9., f["seed"] + 9) * min(1., d / .05) - crease(u, v, wrinkles) * (1., .6)[lv]
        return w

    side = [(.0085, -.0030, (REACH, 0.)), (.0032, .0030, (REACH, .0015)), (-.0012, .0090, None), (-.0026, .0155, None), (-.0004, .0205, (REACH, .0022)), (.0018, .0222, (REACH, 0.))]
    if lv: side = [side[1], side[3], side[-1]]
    pad(kit, "back cushion", cloth, place, line, side, ((.0045, .0115, .024, .042), (.012, .032), ())[lv], height, cells, lods, number=own("cushion", 2), pucker=(.0016, 0., 0.)[lv], seed=f["seed"] + 5.)
    if lv < 2: cord(kit, "back cord", cloth, [place(p.x, p.y, .0228) for p in inward(line, -.0002)], .0032, (4, 3)[lv], flat(0., 0., 1.) - flat(0., 0., 0.), lods, own("cushion", 3))
    # The housing on the shell, which the bar goes into, and the knob that holds the height.
    rear = lambda u, v, w=0.: flat(-u, v, -w)
    bar_w = -.0455
    foot = -.160 + f["lower"] * .5
    if lv < 2:
        s.block(kit, "housing", black, rear, (.088, .150, .0200), radius=.016, edge=.0045, lv=lv, lods=lods, at=(0., foot + .075), out=.0340, depth=.004)
        if lv == 0:
            s.block(kit, "housing collar", black, rear, (.066, .018, .0235), radius=.005, edge=.0022, lv=1, lods=lods, at=(0., foot + .010), out=.0340)
            for u in (-.030, .030): bolt(kit, "housing screw", "Prop_Chrome", rear(u, foot + .128, .0540), rear(0., 0., 1.) - rear(0., 0., 0.), .0042, lods, False, .0022)
        knob = towards(rear(0., foot + .082, .0530), rear(0., 0., 1.) - rear(0., 0., 0.), (1., 0., 0.))
        turned(kit, "height knob", black, [(.0140, 0.), (.0140, .0040), (.0210, .0048), (.0238, .0070, 1), (.0240, .0090, 1), (.0234, .0165, 1), (.0212, .0190, 1), (.0165, .0200), (.0155, .0190), (0., .0192)], (27, 10)[lv], knob, lods, TOUCHED, lobes=9, deep=.0032, wear=False)
        if lv == 0:
            flat_rim = inward(line, .0165)
            at = lambda u, v, w=0.: behind(u, v, groove(u, v, .0165 + from_rim(Vector((u, v)), flat_rim)) + .0003 + w)
            paper(kit, "chair tag", at, (.108, -.118), (.034, .013), -2. if form == "A" else 3., worn("Prop_PlasticWhite"), lods, 0, TAG, own("chair tag", "ABC".index(form)))
    # The bar: from the guide below the seat to the housing, flat steel with a pressed groove.
    high, low = flat(0., foot + .060, bar_w), flat(0., foot - .020, bar_w)
    way = (Vector((low.y, low.z)) - Vector((high.y, high.z))).normalized()
    corner = Vector((low.y, low.z)) + way * ((low.z - .3430) / -way.y)
    path = [Vector((0., p.x, p.y)) for p in fillet((.050, .3430), corner, (high.y, high.z), .085, (9, 4, 2)[lv])]
    h, t = .0250, .0027
    section = [(-h, -t * .7), (-h + .0008, -t), (h - .0008, -t), (h, -t * .7), (h, t * .7), (h - .0008, t), (.0120, t), (.0085, t - .0019), (-.0085, t - .0019), (-.0120, t), (-h + .0008, t), (-h, t * .7)] if lv == 0 else [(-h, -t), (h, -t), (h, t), (-h, t)]
    strip(kit, "bar", steel, path, section, lods, wear=False)


def rests(kit, lv, lods):
    """Two loops of foam with a skin of its own, moulded round a steel core, on straps below the seat. The upper side is wide and was leant on."""
    skin, steel = worn("Prop_PlasticBlack"), worn("Prop_SteelBlack")
    corners = [Vector(p) for p in ((-.128, .3640), (.118, .3640), (.157, .6280), (-.147, .6280))]
    radii, steps, line = (.022, .022, .046, .046), (6, 3, 1)[lv], []
    for k in range(4):
        bend = fillet(corners[k - 1], corners[k], corners[(k + 1) % 4], radii[k], steps)[1:-1]
        line += bend
        ahead = fillet(corners[k], corners[(k + 1) % 4], corners[(k + 2) % 4], radii[(k + 1) % 4], steps)[1]
        line += [bend[-1].lerp(ahead, i / (6, 3, 1)[lv]) for i in range(1, (6, 3, 1)[lv])]
    count, around = len(line), (12, 6, 4)[lv]
    for sign in (-1, 1):
        body, rows = Skin(), []
        for i, p in enumerate(line):
            a, b = line[i - 1], line[(i + 1) % count]
            ahead = (b - a).normalized()
            out = Vector((ahead.y, -ahead.x))
            high = max(0., min(1., (p.y - .575) / .045)) if lv < 2 else float(p.y > .6)
            high = high * high * (3. - 2. * high) * max(0., 1. - max(0., abs(p.x - .005) - .120) / .045)
            wide, thick = .0165 + .0115 * high, .0110 + .0035 * high
            dent = .0016 * high * (.5 + rough(p.x, sign, 14., 4.)) if lv == 0 else 0.
            row = []
            for j in range(around):
                q = 2. * math.pi * (j + .5) / around
                c, d = math.cos(q), math.sin(q)
                u, v = math.copysign(abs(c) ** .55, c) * wide, math.copysign(abs(d) ** .62, d) * thick
                at = p + out * (v - (dent if d > 0. else 0.))
                row.append(body.point(Vector((sign * .268 + u, at.x, at.y)), .0020 if d > .2 and high > .5 else REACH, REACH))
            rows.append(row)
        for a, b in zip(rows, rows[1:] + rows[:1]): body.band(a, b)
        body.made(kit, "arm pad", skin, lods, TOUCHED, solid=True)
        for y in (-.060, .078) if lv < 2 else ():
            solid(kit, "arm strap", steel, [[Vector((u, y + v, z)) for u, v in s.rounded(.165 - 2. * i, .032 - 2. * i, .008 - i, 2, (sign * .196, 0.))] for i, z in ((.0010, .3550), (0., .3560), (0., .3582), (.0010, .3592))], lods, wear=False)
            if lv == 0:
                for x in (.130, .268): bolt(kit, "strap bolt", "Prop_Chrome", (sign * x, y, .3552), (0., 0., -1.), .0050, lods)


def chair(kit, base, form, fabric, arms=False):
    use(kit)
    kitlib.register_slot("Prop_Chrome", (.8, .8, .8), .12)
    data = s.dress(kit, base)
    cloth = worn(fabric)
    worn("Prop_FabricNavy")
    top = .952 if arms else .932
    for lv in range(3 if data.get("trianglesLod2") else 2):
        lods = str(lv)
        star(kit, lv, lods, FORMS[form]["yaw"])
        lift(kit, lv, lods)
        spring_box(kit, lv, lods, form)
        seat(kit, lv, lods, form, cloth, arms)
        back(kit, lv, lods, form, cloth, top)
        if arms: rests(kit, lv, lods)
    if form == "B":
        # Another year's order: the same chair with its plastic in dark grey.
        for part in kit.parts:
            for k, material in enumerate(part.data.materials):
                if material.name == worn("Prop_PlasticBlack"): part.data.materials[k] = kit._material(worn("Prop_PlasticGrey"))
    for part in kit.parts: part["fr_stands"] = True
    s.fits(kit, data)


def build_TaskChair(kit): chair(kit, "Kit_TaskChair", "A", "Prop_FabricCubicle")
def build_TaskChair__B(kit): chair(kit, "Kit_TaskChair", "B", "Prop_FabricCubicle")
def build_TaskChair__C(kit): chair(kit, "Kit_TaskChair", "C", "Prop_FabricCubicle")
def build_TaskChair_Armed(kit): chair(kit, "Kit_TaskChair_Armed", "A", "Prop_FabricChair", True)
def build_TaskChair_Charcoal(kit): chair(kit, "Kit_TaskChair_Charcoal", "A", "Prop_FabricCharcoal", True)
