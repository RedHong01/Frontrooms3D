"""The cherry pieces that came out of a manager's office and a den, for the Unreal build only: a double pedestal desk with fielded drawer
fronts, slides to write on and panelled ends, and a small cabinet on casters with one drawer over one panelled door.

The joinery is unreal_home_wood.py's. Unity's sizes, collision, stands and heaps stay (Tools/Blender/frontrooms_kit/assets/{desk_pedestal,
rolling_cabinet}.py). Blender axes: -y is the side with the drawers, z up, the origin on the floor.
"""
import math
import random

from mathutils import Matrix, Vector

import kitlib
import unreal_shapes as s
from unreal_home_case import LIPPED, OGEE, THUMB, back, begin, thinner
from unreal_home_wood import BRASS, HARDBOARD, LEVELS, bail, door, fibre, hinge, keyhole, knob, plate, rect, slab, sticker, turned
from unreal_shapes import Body, rounded
from unreal_storage import bar

MODELS = {"desk_pedestal": ("Kit_DeskPedestal", "A"), "rolling_cabinet": ("Kit_RollingCabinet", "A")}
SMOOTH_ANGLE = 32.
CHERRY = "Prop_WoodCherry"
# A raised field: a flat middle, a small step, a wide bevel that runs out to a thin edge.
FIELD = [(.0250, 0.), (.0232, -.0003), (.0224, -.0022), (.0210, -.0027), (.0030, -.0082), (.0012, -.0088), (0., -.0104), (0., -.0180)]
# A base moulding: from the carcass over an ogee to the floor.
FOOT = [(.0100, 0.), (.0094, -.0008), (.0088, -.0040), (.0062, -.0068), (.0040, -.0108), (.0026, -.0160), (.0006, -.0190), (0., -.0220), (0., -.0712)]
LYING = Matrix(((1., 0., 0., 0.), (0., 0., -1., 0.), (0., 1., 0., 0.), (0., 0., 0., 1.)))       # a sheet that shows its face to -y


def build_DeskPedestal(kit):
    data = begin(kit, "Kit_DeskPedestal")
    kitlib.register_slot("Prop_Backer", (.20, .13, .07), .8)
    top, yf, yb, foot, deep = .728, -.3290, .3360, .0720, .0190
    front, rear = s.front(yf), s.back(yb)
    for lv, lods in LEVELS:
        more = dict(lv=lv, lods=lods)
        plate(kit, "top", CHERRY, rect(-.685, -.355, .685, .355), s.top(.760), thinner(OGEE, .0320, lv), lv, lods, grown=(1., 0.), tree="top")
        Body().fill(rect(-.640, -.310, .640, .310), [], lambda u, v, w=0.: Vector((-u, v, top - .0004 - w)), 0.).made(kit, "top backer", "Prop_Backer", lods, wear=False)
        for sx in (-1, 1):
            a, b = sorted((sx * .285, sx * .665))
            name, mid = f"p{sx}", sx * .475
            slab(kit, "side", CHERRY, (a, yf, foot), (a + .019, yb, top), "z", ease=.0012, tree=name + "i", **more)
            slab(kit, "side", CHERRY, (b - .019, yf, foot), (b, yb, top), "z", ease=.0012, tree=name + "o", **more)
            slab(kit, "pedestal back", CHERRY, (a + .019, yb - .019, foot), (b - .019, yb, top), "z", ease=.0006, tree=name + "b", **more)
            # Behind the fronts one sees the drawers' boxes, in the dark.
            fibre(kit, "drawer boxes", (.342, top - foot), Matrix.Translation((mid, yf + .0030, (top + foot) / 2.)) @ LYING, .003, lv, lods, HARDBOARD, 7.)
            plate(kit, "plinth", CHERRY, rect(a - .008, yf - .0080, b + .008, yb + .0080), s.top(foot + .0002), thinner(FOOT, .0712, lv), lv, lods, grown=(1., 0.), tree=name + "f", back=False)
            slab(kit, "bottom rail", CHERRY, (a + .019, yf, foot), (b - .019, yf + .019, foot + .021), "x", ease=.0006, tree=name + "r", **more)
            # A slide to write on, above the drawers.
            z = top - .0070
            slab(kit, "slide", CHERRY, (a + .021, yf - .0060, z - .0170), (b - .021, yf + .030, z), "x", ease=.0016, tree=name + "w", **more)
            if lv == 0: knob(kit, lambda u, v, o=0., mid=mid, z=z: Vector((mid + u, yf - .0060 - o * .62, z - .0085 + v)), (0., 0.), .0062, lv, lods)
            z -= .0170 + .0035
            for k, h in enumerate((.1060, .1600, .3300)):
                zc, turn = z - h / 2., (.10 if (sx, k) == (1, 1) else 0.)
                c, n = math.cos(math.radians(turn)), math.sin(math.radians(turn))
                at = lambda u, v, o=0., mid=mid, zc=zc, c=c, n=n: front(mid + u * c - v * n, zc + u * n + v * c, o)
                plate(kit, "drawer front", CHERRY, rect(-.1860, -h / 2., .1860, h / 2.), at, thinner(FIELD, .0180, lv), lv, lods, grown=(1., 0.), tree=f"{name}d{k}", back=False, out=deep)
                face = lambda u, v, o=0., at=at: at(u, v, deep + o)
                bail(kit, face, (0., .004 if k < 2 else .0740), .074, lv, lods, style="bat", loose=(sx, k) == (-1, 1))
                if k == 0 and sx == 1 and lv == 0:
                    keyhole(kit, face, (0., .0360), lods)
                    # The field ends below it, so the lock's case shows.
                    bar(kit, "lock collar", BRASS, [[face(u, .0360 + v, o) for u, v in s.circle(.0108, 20)] for o in (-.0080, .0001)], lods, wear=False)
                z -= h + .0040
            # Panelled ends and backs: the desk stood free in a room.
            high, zc = top - foot - .030, (top + foot) / 2. + .004
            side = (s.right if sx > 0 else s.left)(sx * .665, 0., zc)
            door(kit, name + "end", CHERRY, side, (yb - yf - .030, high), lv, lods, out=.0092, thick=.0092, rail=.062, lip=0.)
            door(kit, name + "bk", CHERRY, lambda u, v, o=0., mid=mid, zc=zc: rear(u - mid, v + zc, o), (.350, high), lv, lods, out=.0092, thick=.0092, rail=.054, lip=0.)
        # Over the knees: a shallow drawer between two stiles, and behind it the apron.
        slab(kit, "apron", CHERRY, (-.285, yf + .0006, top - .1180), (.285, yf + .0200, top), "x", ease=.0008, tree="apron", **more)
        slab(kit, "apron underside", CHERRY, (-.285, yf + .020, top - .1180), (.285, yb - .060, top - .1060), "x", ease=.0006, tree="under", **more)
        at = lambda u, v, o=0.: front(u, top - .0560 + v, o)
        plate(kit, "pencil drawer", CHERRY, rect(-.2760, -.0470, .2760, .0470), at, thinner(FIELD, .0180, lv), lv, lods, grown=(1., 0.), tree="pencil", back=False, out=deep)
        for u in (-.150, .150): bail(kit, lambda p, q, o=0.: at(p, q, deep + o), (u, .004), .074, lv, lods, style="bat")
        # The modesty panel stands back from the visitor's side.
        my, z0, z1 = yb - .0300, .1700, top - .0004
        slab(kit, "modesty panel", CHERRY, (-.285, my - .0160, z0), (.285, my, z1), "x", ease=.0010, tree="modesty", **more)
        door(kit, "mod", CHERRY, lambda u, v, o=0.: s.back(my)(u, v + (z0 + z1) / 2., o), (.540, z1 - z0 - .020), lv, lods, out=.0092, thick=.0092, rail=.060, lip=0.)
    s.fits(kit, data, .0045)
    for part in kit.parts: part["fr_stands"] = True


def wheel(kit, x, y, trail, lv, lods):
    """A plate caster: a plate with four screws, a race, a fork bent from one strip, a hard wheel on an axle."""
    top, r = .0650, .0250
    turn = Matrix.Translation((x, y, 0.)) @ Matrix.Rotation(math.radians(random.Random(f"wheel {x:.2f} {y:.2f}").uniform(-9., 9.)), 4, "Z")
    place = lambda u, v, w: turn @ Vector((u, v, w))
    up = lambda u, v, o=0.: place(u, v, top - .0022 + o)
    plate(kit, "caster plate", BRASS, lambda d: rounded(.0460 - 2. * d, .0460 - 2. * d, .0060 - d, (3, 1)[lv]), up, [(.0004, .0022), (0., .0018), (0., 0.)], lv, lods, wear=False)
    n = (16, 7)[lv]
    turned(kit, "caster race", BRASS, [(.0140, top - .0100), (.0165, top - .0085), (.0165, top - .0045), (.0140, top - .0022)] if lv == 0 else [(.0160, top - .0095), (.0160, top - .0022)], turn, n, lods, wear=False)
    axle = trail
    for sx in (-1., 1.):
        line = [(axle - .0085, r - .0070), (axle + .0000, r - .0100), (axle + .0085, r - .0070), (axle + .0100, r + .0020), (.0110, top - .0120), (.0100, top - .0090), (-.0100, top - .0090), (-.0110, top - .0120), (axle - .0100, r + .0020)]
        bar_ = [[place(sx * u, v, w) for v, w in line] for u in (.0112, .0128)]
        bar(kit, "caster fork", BRASS, bar_, lods, wear=False)
    bar(kit, "caster yoke", BRASS, [[place(u, v, w) for v, w in ((-.0100, top - .0105), (.0100, top - .0105), (.0100, top - .0088), (-.0100, top - .0088))] for u in (-.0128, .0128)], lods, wear=False)
    spin = turn @ Matrix.Translation((0., axle, r)) @ Matrix.Rotation(math.pi / 2., 4, "Y")
    tread = [(.0060, -.0070), (.0150, -.0062), (.0185, -.0078), (.0225, -.0082), (.0246, -.0062), (.0250, -.0020), (.0250, .0020), (.0246, .0062), (.0225, .0082), (.0185, .0078), (.0150, .0062), (.0060, .0070)] if lv == 0 else [(.0235, -.0082), (.0250, 0.), (.0235, .0082)]
    turned(kit, "wheel", "Prop_Rubber", tread, spin, (24, 10)[lv], lods, wear=False)
    if lv == 0: turned(kit, "axle", BRASS, [(.0030, -.0146), (.0042, -.0138), (.0042, -.0128), (.0022, -.0124), (.0022, .0124), (.0042, .0128), (.0042, .0138), (.0030, .0146)], spin, 8, lods, wear=False)


def build_RollingCabinet(kit):
    data, dice = begin(kit, "Kit_RollingCabinet"), random.Random("rolling")
    kitlib.register_slot("Prop_Rubber", (.02, .02, .02), .8)
    cx, yf, yb, z0, z1 = .2440, -.2050, .2230, .0900, .5980
    front = s.front(yf)
    for lv, lods in LEVELS:
        more = dict(lv=lv, lods=lods)
        for sx in (-1, 1): slab(kit, "side", CHERRY, (min(sx * (cx - .018), sx * cx), yf, z0), (max(sx * (cx - .018), sx * cx), yb, z1), "z", ease=.0012, tree=f"s{sx}", **more)
        slab(kit, "top rail", CHERRY, (-cx + .018, yf, z1 - .018), (cx - .018, yf + .060, z1), "x", ease=.0006, tree="t", **more)
        slab(kit, "bottom", CHERRY, (-cx + .018, yf, z0), (cx - .018, yb - .006, z0 + .018), "x", ease=.0006, tree="b", **more)
        fibre(kit, "inside", (2. * cx - .036, z1 - z0), Matrix.Translation((0., yf + .0025, (z0 + z1) / 2.)) @ LYING, .003, lv, lods, HARDBOARD, 7.)
        plate(kit, "top", CHERRY, rect(-.2500, -.2300, .2500, .2250), s.top(.6200), thinner(THUMB, .0220, lv), lv, lods, grown=(1., 0.), tree="top")
        plate(kit, "base moulding", CHERRY, rect(-cx - .0040, yf - .0230, cx + .0040, yb + .0030), s.top(z0 + .0002), [(.0080, 0.), (.0074, -.0008), (.0066, -.0032), (.0030, -.0062), (.0008, -.0094), (0., -.0126), (0., -.0232), (.0016, -.0250)] if lv == 0 else [(.0080, 0.), (0., -.0100), (0., -.0250)], lv, lods, grown=(1., 0.), tree="base")
        # The drawer hangs a hair askew over the door.
        zc, turn = z1 - .0030 - .0590, .16
        c, n = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        at = lambda u, v, o=0.: front(u * c - v * n, zc + u * n + v * c, o)
        plate(kit, "drawer front", CHERRY, rect(-.2425, -.0590, .2425, .0590), at, thinner(LIPPED, .0200, lv), lv, lods, grown=(1., 0.), tree="drawer", back=False, out=.0200)
        knob(kit, lambda u, v, o=0.: at(u, v, .0200 + o), (0., 0.), .0150, lv, lods)
        low, high = z0 + .0030, zc - .0590 - .0030
        zd = (low + high) / 2.
        door(kit, "door", CHERRY, lambda u, v, o=0.: front(u, zd + v, o), (.4850, high - low), lv, lods, out=.0200, thick=.0200, rail=.058, lip=.0050, ogee=False)
        knob(kit, lambda u, v, o=0.: front(u, zd + v, .0200 + o), (.2070, (high - low) / 2. - .0500), .0136, lv, lods)
        for v in (-(high - low) / 2. + .060, (high - low) / 2. - .060): hinge(kit, lambda u, w, o=0., v=v: s.left(-.2428, 0., 0.)(u, w, o), (-(yf - .0020), zd + v), .0480, lv, lods, radius=.0032)
        behind = back(kit, -cx + .006, cx - .006, z0 + .004, z1, yb - .0030, lv, lods, dice)
        if lv == 0: sticker(kit, behind, (.060, .120), (.090, .072), "maker", lv, lods, -1.6)
        for sx in (-1., 1.):
            for y, trail in ((yf + .0040, -.0060), (yb - .0260, .0060)): wheel(kit, sx * (cx - .0230), y, trail, lv, lods)
    s.fits(kit, data, .0045)
    for part in kit.parts: part["fr_stands"] = True
