"""The corridor's bumper rail for the Unreal build only: Unity's tile of 1.2 m with two grooves drawn into its face, and the tiles where
a run of them ends. There the vinyl stopped as if sawn off. A real one has a moulded cap that is pushed over the end and comes back to
the wall. FrontRoomsRunDressing.cpp picks the tile; A is the end at +x in the game's own axes of the model, B the one at -x.

Origin, height, depth, length and the finishes the title counts by number are Unity's (run_bumper_rail.py).
"""
import math

import _run_b_common as B
import run_bumper_rail as unity
from unreal_janitor_cart import fine, loft
from mathutils import Vector

SMOOTH_ANGLE, REFINE = 34.0, False
VINYL, ALU = unity.VINYL, unity.ALU
NAMES = ("Kit_BumperRail_1200", "Kit_BumperRail_1200_A", "Kit_BumperRail_1200_B", "Kit_BumperRail_1200_AB")
SLOTS = {name: ((VINYL, ALU),) * 3 for name in NAMES}
HALF, HIGH, BACK, DEEP = unity.L / 2, unity.H / 2, -unity.STAND, unity.DEEP
CAP, NOSE = .072, .052                    # how much of the tile the cap takes, and how much of that curves back


def section(lv, proud=0., deep=1., tall=1.):
    """The outline of the vinyl, (y, z), from the back at the foot over the face to the back on top."""
    corner = fine(lv, 5, 2, 1)
    r, face, high = .012, BACK - DEEP - proud, HIGH + proud
    points = [(BACK, -high)]
    points += [(face + r - r * math.sin(a), -high + r - r * math.cos(a)) for a in (math.radians(90. * k / corner) for k in range(corner + 1))]
    for middle in (-.046, .046) if lv == 0 else ():
        # A groove, as the die left it.
        points += [(face - .0016 + .0020 * w, middle + .0036 * z) for z, w in ((-1., 0.), (-.62, .30), (-.25, 1.), (.25, 1.), (.62, .30), (1., 0.))]
        if middle < 0.: points += [(face - .0021, -.020), (face - .0023, 0.), (face - .0021, .020)]
    if lv: points.append((face - .002, 0.))
    points += [(face + r - r * math.cos(a), high - r + r * math.sin(a)) for a in (math.radians(90. * k / corner) for k in range(corner + 1))]
    points.append((BACK, high))
    return [(BACK + (y - BACK) * deep, z * tall) for y, z in points]


def tile(kit, lv, ends):
    """ends: which ends are capped, -1 and 1 in the model's own x."""
    at = lambda x, outline: [Vector((x, y, z)) for y, z in outline]
    from_, to = (-HALF + (CAP - .002 if -1 in ends else 0.)), (HALF - (CAP - .002 if 1 in ends else 0.))
    loft(kit, "vinyl", [at(from_, section(lv)), at(to, section(lv))], VINYL)
    for end in ends:
        rings = [at(end * (HALF - CAP), section(lv, 0.)), at(end * (HALF - CAP + .0008), section(lv, .0010)), at(end * (HALF - NOSE), section(lv, .0010))]
        steps = fine(lv, 9, 4, 2)
        for k in range(1, steps + 1):
            a = math.radians(90. * k / steps)
            rings.append(at(end * (HALF - NOSE + NOSE * math.sin(a)), section(lv, .0010, max(math.cos(a), .02), 1. - .16 * (1. - math.cos(a)))))
        loft(kit, "cap", rings if lv < 2 else rings[1:], VINYL)
    kit.box((to - from_, .004 if lv < 2 else -BACK, .126 if lv < 2 else .090), ((from_ + to) / 2, BACK + .002 if lv < 2 else BACK / 2, 0.), ALU, bevel=0., segments=0, name="retainer")
    if lv < 2:
        for x in (-.45, .45):
            B.cyl(kit, .010, -BACK - .004, (x, (BACK + .004) / 2, 0.), ALU, lv=1, rot=(90, 0, 0), w=.0012, name="standoff", lo=12)


def _build(ends):
    def build(kit):
        B.levels(kit, lambda k, lv: tile(k, lv, ends))
        kit.no_collider()
        kit.tag("wall_decor", "run", "run_b")
        B.lod_meta(kit, (3., 9., 0.), unity.BUDGET)
    return build


# The model's x runs against the game's.
build, build_a, build_b, build_ab = _build(()), _build((-1,)), _build((1,)), _build((-1, 1))
