"""The office copier for the Unreal build only, built like the analogue floor models of about 1990 to 1994: a base on casters, two side posts
with paper drawers between them, a cover in front that reaches over the posts' shoulders, the scanner on top with its sloping panel, a
lid on hinges, and a tray that hangs on the left flank.

Size, collision, the place for things on the lid, and the anchors at the panel and on the tray stay Unity's (assets/copier.py). Two forms:
A with three drawers, a key counter and copies in the tray; B on a storage cabinet, with a dark lid, a memo on the front and an original
that somebody forgot under the lid. Words and keys are in unreal_machines_copier_prints.py.
"""
import math
import random

from mathutils import Matrix, Vector

import kitlib
import unreal_shapes as s
from unreal_computers import paper
from unreal_desktop import LETTER, Heap
from unreal_machines import Print, louvres, moulding, screw, stands
from unreal_machines_copier_prints import KEYS, at
from unreal_machines_parts import adjuster, bar, box, caster, cut, panel, ribs, shape, strip
from unreal_shapes import Body, block, circle, hole, opening, rounded
from unreal_wear import LABEL, NOTE, PAGE, TAG, TOUCHED, VENT, own, use, worn

MODELS = {"copier": ("Kit_Copier", "AB")}
SMOOTH_ANGLE, REFINE = 34., False
ART = "Prop_CopierPanel"
kitlib.register_slot(ART, (.5, .5, .46), .5)
CX, W = -.008, .600                                         # the middle and the width of the body
X0, X1 = CX - W / 2., CX + W / 2.
FRONT, COVER, REAR = -.290, -.298, .280                     # the posts, the covers between them, the back
POST = .046
BASE, SPLIT, TOP = .068, .450, .982                         # underside of the cabinet, joint to the engine, top of the engine
DECK, GLASS, LID = .990, 1.086, 1.126                       # underside of the scanner, its top, the top of the lid
SLOPE = ((-.284, 1.036), (-.142, 1.082))                    # the panel lies where Unity's does
EXIT, TILT = .872, 12.


def console(u, v, w=0.):
    """The sloping panel: u along the machine, v up the slope, w out of it."""
    (y0, z0), (y1, z1) = SLOPE
    a = math.atan2(z1 - z0, y1 - y0)
    return Vector((CX + u, (y0 + y1) / 2. + v * math.cos(a) - w * math.sin(a), (z0 + z1) / 2. + v * math.sin(a) + w * math.cos(a)))


def drawer(kit, name, z0, z1, number, card, lv, lods, B, K, art):
    """A paper drawer: fine grooves across its front, a pocket to pull it by, a card with the size of the paper."""
    wide, high, n = .502, z1 - z0, (4, 2)[lv]
    face, out = s.front(COVER, CX, (z0 + z1) / 2.), 0.
    outline = box(wide, high, .0040, n)
    edge = .0016
    body = Body()
    body.rings(s.bevel(face, outline, edge, (3, 1)[lv]) + [[face(u, v, -.0260) for u, v in outline(0.)]])
    u0, v0, v1 = -wide / 2. + .0070, -high / 2. + .0068, high / 2. - .0068
    pull, tag = (.1180, .0400), (.0560, .0400)
    px, pz = .0970, high / 2. - .0350 if high > .13 else 0.
    # The grooves end before the pocket; from there on the front is calm.
    u1 = px - pull[0] / 2. - .0160
    field = lambda more: [(u1 + more, v0 - more), (u1 + more, v1 + more), (u0 - more, v1 + more), (u0 - more, v0 - more)]
    well, seat = hole(pull[0], pull[1], .0050, n, (px, pz)), hole(tag[0] - .003, tag[1] - .0010, .0020, n, (px + pull[0] / 2. + tag[0] / 2. + .0060, pz))
    inner = [opening(kit, name + " pocket", body, face, well, .0240, lv, .0022, None, lods), opening(kit, name + " card seat", body, face, seat, .0008, lv, .0004, None, lods)]
    body.fill(lambda d: outline(edge + d), [field] + inner, face)
    ribs(body, face, u0, u1, v0, v1, .0092, .0013, .0026, 0., v0 + .0046, lv > 0)
    body.made(kit, name, B, lods, None, own("copier " + name, number))
    # The pocket runs up behind its upper edge, where the fingers go.
    w, h = pull[0] / 2., pull[1] / 2.
    back = Body()
    rows = [(-h, -.0236), (-h * .30, -.0238), (h * .55, -.0210), (h, -.0150)]
    made = [[back.mesh.verts.new(face(px + x, pz + v, d)) for x in (-w, w)] for v, d in rows]
    for a, b in zip(made, made[1:]): back.mesh.faces.new((a[0], a[1], b[1], b[0]))
    back.made(kit, name + " pocket back", B, lods, TOUCHED, own("copier " + name, number), wear=False)
    block(kit, name + " lip", B, face, (pull[0] - .003, .0100, .0026), .0030, .0020, max(1, lv), lods, (px, pz + h - .0010), -.0024, kind=TOUCHED, number=own("copier " + name, number))
    art.flat(card, face, (tag[0] - .0060, tag[1] - .0040), (px + pull[0] / 2. + tag[0] / 2. + .0060, pz), -.0006)


def base(kit, form, lv, lods, B, G, K):
    """Casters, feet against tipping, the pan, and the cabinet with two drawers or one door."""
    STEEL = worn("Prop_SteelBlack")
    for x, y, turn in ((-.2560, -.2340, 24.), (.2560, -.2300, -38.), (-.2540, .2240, 12.), (.2540, .2240, 76.)): caster(kit, CX + x, y, .060, lods, lv, .0240, turn)
    for x in (-.1960, .1960): adjuster(kit, CX + x, -.2560, .0540, lods, lv)
    block(kit, "skirt", STEEL, s.front(-.2660, CX, .0480), (.3500, .0340, .0), .0020, .0010, max(1, lv), lods, (0., 0.), 0., .0200)
    n = (4, 1)[lv]
    plan = lambda w, d, r, z: [Vector((CX + u, -.004 + v, z)) for u, v in rounded(w, d, r, n)]
    Body().rings([plan(.556, .530, .006, BASE + .001), plan(.560, .534, .008, BASE - .002), plan(.560, .534, .008, .0530), plan(.552, .526, .005, .0500)], close=True).made(kit, "base pan", STEEL, lods, None)
    zc, high = (BASE + SPLIT - .002) / 2., SPLIT - .002 - BASE
    face = s.front(FRONT, CX, zc)
    outline = box(W - .006, high, .0026, n)
    ring = lambda y, inset: [s.front(y, CX, zc)(u, v) for u, v in outline(inset)]
    body = Body().rings(s.bevel(face, outline, .0018, (3, 1)[lv]) + [ring(REAR - .0018, 0.), ring(REAR, .0018)])
    bay = hole(W - 2. * POST, high - .0160, .0040, n, (0., -.0005))
    body.fill(lambda d: outline(.0018 + d), [opening(kit, "drawer bay", body, face, bay, .0300, lv, .0010, K, lods)], face)
    body.fill(lambda d: outline(.0018 + d), [], s.back(REAR, CX, zc))
    # Folded steel, not plastic: thin edges, a shade greyer, a slot in each side to lift it by, screws near the corners.
    SHEET, side = worn("Prop_SteelAlmond"), W / 2. - .0030
    body.mesh.normal_update()
    for x, plane in ((CX - side, s.left(CX - side)), (CX + side, s.right(CX + side))): cut(body, 0, x, plane, [rounded(.1060, .0300, .0100, n, (0., .3880))])
    body.made(kit, "cabinet", SHEET, lods)
    for x, plane in ((CX - side, s.left(CX - side)), (CX + side, s.right(CX + side))):
        cup = Body()
        cup.rings([[plane(u, v, 0.) for u, v in rounded(.1060, .0300, .0100, n, (0., .3880))], [plane(u, v, -.0180) for u, v in rounded(.1040, .0260, .0090, n, (0., .3900))]], inward=True, close=True)
        cup.made(kit, "lift grip", SHEET, lods, TOUCHED)
        if lv == 0:
            for u in (-.2480, .2480):
                for v in (.0980, .4200): screw(kit, plane, (u, v), .0040, lods, turn=u * 9. + v)
    low, top = BASE + .0262, SPLIT - .0112
    block(kit, "kick strip", G, s.front(COVER + .0060, CX, BASE + .0160), (.5040, .0150, .0), .0020, .0010, lv, lods, (0., 0.), 0., .0200)
    if form == "B":
        # A cupboard for paper: one steel door and its grip. No lock on it: it would send people to look for a key.
        door = s.front(COVER, CX, (low + top) / 2.)
        panel(kit, "cabinet door", SHEET, door, box(.502, top - low, .0030, n), 0., .0018, lv, lods, depth=.0260,
              holes=[(hole(.1240, .0300, .0060, n, (.1500, (top - low) / 2. - .0420)), .0200, SHEET, .0020)])
        block(kit, "cabinet grip", SHEET, door, (.1200, .0070, .0036), .0030, .0016, max(1, lv), lods, (.1500, (top - low) / 2. - .0262), -.0030, kind=TOUCHED)
    return low, top


def engine(kit, form, lv, lods, B, G, K, art):
    """The body: posts with shoulders, the first drawer, the dark band, the big cover, both flanks and the back."""
    n = (4, 1)[lv]
    zc, high = (SPLIT + .004 + TOP) / 2., TOP - SPLIT - .004
    face, up = s.front(FRONT, CX, zc), lambda z: z - zc
    outline = box(W, high, .0100, n)
    ring = lambda y, inset: [s.front(y, CX, zc)(u, v) for u, v in outline(inset)]
    shoulder, head = .7680, TOP - .0060
    tee = lambda grow, r: shape([(-.2500 - grow, up(.4600)), (.2500 + grow, up(.4600)), (.2500 + grow, up(shoulder) - grow), (.2920 + grow, up(shoulder) - grow), (.2920 + grow, up(head) + grow), (-.2920 - grow, up(head) + grow),
                                 (-.2920 - grow, up(shoulder) - grow), (-.2500 - grow, up(shoulder) - grow)], r, n)
    body = Body().rings(s.bevel(face, outline, .0045, (3, 1)[lv]) + [ring(REAR - .0045, 0.), ring(REAR - .0010, .0015)])
    bay = tee(.0020, [.002, .002, .006, .006, .010, .010, .006, .006])
    body.fill(lambda d: outline(.0045 + d), [opening(kit, "engine bay", body, face, lambda more: bay(-more), .0300, lv, .0010, K, lods)], face)
    body.fill(lambda d: outline(.0015 + d), [lambda d: circle(.0580 + d, (32, 12)[lv], (-.1500, .6150 - zc))], s.back(REAR - .0010, CX, zc))
    # The flank is open where the copies come out.
    body.mesh.normal_update()
    cut(body, 0, X0, s.left(X0, 0., 0.), [rounded(.3320, .0300, .0080, n, (0., EXIT + .0030))])
    body.made(kit, "engine body", B, lods)
    # The joints above and below are open and dark.
    for z0, z1 in ((SPLIT - .0060, SPLIT + .0080), (TOP - .0040, DECK + .0040)):
        ring_ = lambda z: [Vector((CX + u, -.006 + v, z)) for u, v in rounded(W - .020, .556, .006, n)]
        Body().rings([ring_(z1), ring_(z0)]).made(kit, "joint", K, lods, wear=False)
    drawer(kit, "drawer 1", .4640, .5720, 1, "letter", lv, lods, B, K, art)
    # The dark band with the kind of machine on it.
    band = s.front(COVER + .0010, CX, .5920)
    block(kit, "band", G, band, (.5020, .0320, .0), .0020, .0010, lv, lods, (0., 0.), 0., .0240)
    art.flat("band", band, (.4900, .0240), (0., 0.), .0003)
    # The big cover hangs over the posts' shoulders and swings down on two straps; one opens it by the pockets in its upper corners.
    cover = s.front(COVER, CX, 0.)
    line = shape([(-.2500, .6110), (.2500, .6110), (.2500, shoulder), (.2920, shoulder), (.2920, head), (-.2920, head), (-.2920, shoulder), (-.2500, shoulder)], [.0060, .0060, .0080, .0100, .0140, .0140, .0100, .0080], (6, 2)[lv])
    grips = [(hole(.0760, .0170, .0070, n, (x, head - .0300)), .0150, B, .0030) for x in (-.2280, .2280)]
    panel(kit, "front cover", B, cover, line, .0020, .0060, lv, lods, depth=.0220, holes=grips)
    if lv == 0:
        for x in (-.2280, .2280): block(kit, "cover grip", B, cover, (.0730, .0062, .0026), .0026, .0016, 1, lods, (x, head - .0220), -.0006, kind=TOUCHED)
    if form == "B":
        sheet = s.front(COVER - .0020, CX, 0.)
        paper(kit, "memo", sheet, (-.0760, .8060), LETTER, -1.3, worn("Prop_PlasticWhite"), lods, lv, PAGE, own("copier memo", 5), .0060, .0004)
        for x, turn in ((-.1560, 12.), (.0100, -7.)): paper(kit, "tape", sheet, (x, .9400 + .0010 * turn), (.0190, .0360), turn, worn("Prop_PlasticWhite"), lods, lv, LABEL, own("copier tape", int(turn)), 0., .0011)
    flanks(kit, form, lv, lods, B, G, K, art)
    rear(kit, form, lv, lods, B, G, K, art)


def flanks(kit, form, lv, lods, B, G, K, art):
    n = (4, 1)[lv]
    zc = (SPLIT + TOP) / 2.
    left, right = s.left(X0, 0., 0.), s.right(X1, 0., 0.)
    # Left: a cover that is screwed on, the slot where the copies come out, louvres below.
    slot = hole(.3260, .0230, .0060, n, (0., EXIT + .0030))
    panel(kit, "left cover", B, left, box(.5160, .4980, .0100, n, (0., zc + .0010)), .0020, .0014, lv, lods, holes=[(slot, .0300, K, .0016)])
    for k in range(4 if lv == 0 else 0):
        x = -.1200 + .0800 * k
        s.cable(kit, "exit roller", "Prop_Rubber", [Vector((X0 + .0120, -x + w, EXIT - .0010)) for w in (-.0130, .0130)], .0062, 10, lods)
    if lv == 0: s.cable(kit, "exit shaft", "Prop_Chrome", [Vector((X0 + .0120, y, EXIT - .0010)) for y in (-.1600, .1600)], .0026, 6, lods)
    louvres(kit, "left louvre", B, s.left(X0 - .0020, 0., 0.), .2300, .0155, 8 if lv == 0 else 4, lods, (-.0600, .6750), .0042, VENT, "Prop_Rubber" if lv == 0 else None) if lv == 0 else \
        louvres(kit, "left louvre", B, s.left(X0 - .0020, 0., 0.), .2300, .0310, 4, lods, (-.0600, .6750), .0042, VENT, None)
    if lv == 0:
        for y, z in ((-.2400, .4900), (.2400, .4900), (-.2400, .9450), (.2400, .9450)): screw(kit, s.left(X0 - .0020, 0., 0.), (y, z), .0038, lods, turn=y * 11. + z)
    # Right: the door to a jam, the folded table for single sheets on it, the counter's socket and the switch.
    panel(kit, "right cover", B, right, box(.5160, .4980, .0100, n, (0., zc + .0010)), .0020, .0014, lv, lods,
          holes=[(hole(.3560, .4100, .0080, n, (.0420, .7280)), .0016, K, .0008), (hole(.0240, .0320, .0026, n, (-.2050, .5800)), .0016, K, .0008)])
    jam = s.right(X1, 0., 0.)
    panel(kit, "jam door", B, jam, box(.3510, .4050, .0060, n, (.0420, .7280)), .0022, .0014, lv, lods, holes=[(hole(.0800, .0240, .0060, n, (-.0740, .9080)), .0020, B, .0016)])
    table = s.right(X1 + .0010, 0., 0.)
    panel(kit, "sheet table", G if form == "A" else B, table, box(.3000, .2300, .0090, n, (.0480, .6900)), .0110, .0030, lv, lods, holes=[(hole(.0900, .0170, .0070, n, (.0480, .7900)), .0080, G if form == "A" else B, .0024)], kind=TOUCHED)
    if lv == 0:
        for y, z in ((-.2400, .4900), (.2400, .4900), (-.2400, .9450), (.2400, .9450)): screw(kit, s.right(X1 + .0020, 0., 0.), (y, z), .0038, lods, turn=y * 11. + z)
        for k in range(5): block(kit, "table rib", G if form == "A" else B, s.right(X1 + .0120, 0., 0.), (.2500, .0030, .0010), .0014, .0006, 2, lods, (.0480, .6000 + .0120 * k))
    s.cable(kit, "table hinge", G if form == "A" else B, [Vector((X1 + .0072, y, .5700)) for y in (-.0860, .1820)], .0056, (12, 6)[lv], lods)
    for y in (-.0980, .1940): block(kit, "table lug", B, s.right(X1 + .0010, y, .5740), (.0180, .0240, .0140), .0050, .0024, max(1, lv), lods)
    rock = s.right(X1, -.2050, .5800)
    rocker(kit, rock, lv, lods, K)
    if lv == 0: moulding(kit, "switch rim", K, s.right(X1 + .0020, -.2050, .5800), hole(.0240, .0320, .0026, n), [(.0040, 0.), (.0034, .0018), (.0008, .0018), (0., .0008), (0., -.0010)], lods, wear=False)
    if form == "A":
        # The counter that says whose copies these are plugs into the flank.
        block(kit, "key counter", G, s.right(X1 + .0020, -.2050, .7010), (.0640, .0820, .0190), .0060, .0026, lv, lods, (0., 0.), 0., kind=TOUCHED)
        art.flat("counter", s.right(X1 + .0210, -.2050, .7010), (.0270, .0090), (0., .0160), .0003)
        if lv == 0:
            for v in (-.0300, -.0250, -.0200): block(kit, "counter grip", G, s.right(X1 + .0210, -.2050, .7010), (.0420, .0022, .0010), .0010, .0005, 2, lods, (0., v))
            moulding(kit, "counter rim", K, s.right(X1 + .0210, -.2050, .7010), hole(.0270, .0090, .0010, 2, (0., .0160)), [(.0022, 0.), (.0016, .0012), (.0002, .0012), (0., .0002)], lods, wear=False)
    else:
        panel(kit, "counter blank", B, s.right(X1 + .0020, -.2050, .7010), box(.0560, .0740, .0050, n), .0016, .0008, lv, lods)
        if lv == 0:
            for z in (-.0280, .0280): screw(kit, s.right(X1 + .0036, -.2050, .7010), (0., z), .0032, lods, turn=z * 40.)


def rocker(kit, plane, lv, lods, K):
    """The main switch: two faces that lean against each other."""
    body = Body()
    w, h = .0096, .0136
    rows = [(-h, .0040), (-.0008, .0010), (h, -.0016), (h, -.0055)]
    made = [[body.mesh.verts.new(plane(x, v, o)) for x in (-w, w)] for v, o in [(-h, -.0055)] + rows]
    for a, b in zip(made, made[1:]): body.mesh.faces.new((a[0], a[1], b[1], b[0]))
    for side, way in ((0, 1), (1, -1)): body.mesh.faces.new([row[side] for row in made][::way])
    body.made(kit, "switch", K, lods, TOUCHED, wear=False)
    if lv == 0:
        # On and off, as everywhere.
        low, high = (lambda u, v, o=0.: plane(u, -.0072 + v, .0026 - v * .234 + o)), (lambda u, v, o=0.: plane(u, .0064 + v, -.0004 - v * .181 + o))
        Body().fill(rounded(.0010, .0046, .0004, 1), [], low, .0003).made(kit, "switch mark", worn("Prop_PlasticWhite"), lods, wear=False)
        Body().rings([[high(u, v, .0003) for u, v in circle(.0024, 16)], [high(u, v, .0003) for u, v in circle(.0016, 16)]], inward=True).made(kit, "switch mark", worn("Prop_PlasticWhite"), lods, wear=False)


def rear(kit, form, lv, lods, B, G, K, art):
    """The side that faces the wall: a sheet with vents, a fan behind its guard, the filter, the cord."""
    n = (4, 1)[lv]
    back = s.back(REAR - .0010, CX, 0.)
    zc = (SPLIT + TOP) / 2.
    fan = lambda more, m=(32, 12)[lv]: circle(.0560 + more, m, (-.1500, .6150))
    panel(kit, "back cover", B, back, box(.5700, .4960, .0060, n, (0., zc)), .0020, .0010, lv, lods, holes=[(fan, .0200, K, .0012)])
    face = s.back(REAR + .0010, CX, 0.)
    louvres(kit, "rear louvre", B, face, .1700, .0160, 6 if lv == 0 else 3, lods, (.1400, .8400), .0050, VENT, "Prop_Rubber" if lv == 0 else None)
    louvres(kit, "rear louvre", B, face, .1700, .0160, 6 if lv == 0 else 3, lods, (-.1200, .8400), .0050, VENT, "Prop_Rubber" if lv == 0 else None)
    if lv == 0:
        hub = s.back(REAR - .0110, CX, 0.)
        Body().rings([[hub(u, v, .0050) for u, v in circle(.0180, 18, (-.1500, .6150))], [hub(u, v, .0) for u, v in circle(.0200, 18, (-.1500, .6150))]]).fill(circle(.0180, 18, (-.1500, .6150)), [], hub, .0050).made(kit, "fan hub", K, lods, wear=False)
        for k in range(7):
            a = 2. * math.pi * k / 7.
            blade = Body()
            rows = [[hub(-.1500 + r * math.cos(a + d), .6150 + r * math.sin(a + d), o) for d, o in ((-.24, -.0010), (.24, .0050))] for r in (.0190, .0520)]
            made = [[blade.mesh.verts.new(p) for p in row] for row in rows]
            blade.mesh.faces.new((made[0][0], made[1][0], made[1][1], made[0][1]))
            blade.mesh.normal_update()
            for face_out in blade.mesh.faces:
                if face_out.normal.y < 0.: face_out.normal_flip()
            blade.made(kit, "fan blade", K, lods, wear=False)
        for r in (.0160, .0290, .0420, .0550): s.cable(kit, "fan guard", "Prop_Chrome", [face(u, v, .0030) for u, v in circle(r, 24, (-.1500, .6150)) + circle(r, 24, (-.1500, .6150))[:1]], .0011, 4, lods)
        for a in (.6, 2.17, 3.74, 5.31): s.cable(kit, "fan guard", "Prop_Chrome", [face(-.1500 + r * math.cos(a), .6150 + r * math.sin(a), .0036) for r in (.0150, .0600)], .0012, 4, lods)
        for u in (-.2700, .2700):
            for z in (.4900, .9450): screw(kit, face, (u, z), .0038, lods, turn=u * 7. + z)
        art.flat("rating", face, (.0900, .0560), (.1500, .6700))
    # A pocket in the cabinet to move the machine by, and the cord down the back.
    low = s.back(REAR, CX, 0.)
    Body().fill(rounded(.1600, .0280, .0100, n, (0., .3700)), [], low, .0004).made(kit, "hand hold", K, lods, wear=False)
    ix, iz = .030, .530
    block(kit, "inlet", K, face, (.0500, .0420, .0160), .0040, .0016, max(1, lv), lods, (-ix, iz))
    cord = [(CX + ix, REAR + .016, iz), (CX + ix, REAR + .034, iz - .006), (CX + ix + .004, REAR + .048, iz - .050), (CX + ix + .009, REAR + .052, .2000), (CX + ix + .015, REAR + .050, .0330), (CX + ix + .025, REAR + .052, .0052), (CX + ix + .070, REAR + .062, .0052), (CX + ix + .140, REAR + .069, .0052)]
    s.cable(kit, "power cord", "Prop_Rubber", s.curve(cord, (5, 2)[lv]), .0046, (9, 4)[lv], lods)


def scanner(kit, form, lv, lods, B, G, K, art):
    """The upper unit: the sloping panel in front, the glass under its lid behind."""
    n = (4, 1)[lv]
    half = .3060
    profile = shape([(-.3020, DECK), (-.1300, DECK), (-.1300, GLASS - .0001), SLOPE[0], (-.3020, 1.0200)], [.0060, .0020, .0040, .0100, .0110], (5, 2)[lv])
    desk(kit, form, lv, lods, B, G, K, art, profile, half)
    vents = [(hole(.3000, .0050, .0024, n, (-.0700, 1.0080 + .0140 * k)), .0100, K, .0008) for k in range(4)] if lv == 0 else []
    bar(kit, "scanner", B, box(.4120, GLASS - DECK, .0070, n, (.0780, (DECK + GLASS) / 2.)), CX - half + .0010, CX + half - .0010, .0060, lv, lods, left=vents)
    if lv > 0:
        for k in range(4): Body().fill(rounded(.3000, .0050, .0020, 1, (-.0700, 1.0080 + .0140 * k)), [], s.left(CX - half + .0010), .0004).made(kit, "scanner louvre", K, lods, VENT, wear=False)
    else:
        for y in (-.1000, .2600): screw(kit, s.left(CX - half + .0010), (-y, 1.0720), .0034, lods, turn=y * 9.)
        for y in (-.1000, .2600): screw(kit, s.right(CX + half - .0010), (y, 1.0720), .0034, lods, turn=y * 7.)
    # Under the lid: the edge of the white cloth that lies on the glass.
    deep, mid = .3740, .0730
    lid = s.top(GLASS, CX, mid)
    block(kit, "lid cloth", worn("Prop_PlasticWhite"), lid, (.5620, .3580, .0060), .0060, .0010, max(1, lv), lods, (0., 0.))
    cover = B if form == "A" else G
    plate = s.top(GLASS + .0050, CX, mid)
    thick = LID - GLASS - .0050
    line = lambda more: rounded(.4700 + 2. * more, .2760 + 2. * more, .0140 + more, n)
    panel(kit, "lid", cover, plate, box(.5760, deep, .0120, (5, 2)[lv]), thick, .0060, lv, lods, groove=(line, .0046, .0014), number=own("copier lid " + form, 1))
    y0 = mid - deep / 2.
    lip = [(y0 + .0030, LID - .0085), (y0 - .0076, LID - .0085), (y0 - .0104, LID - .0097), (y0 - .0114, LID - .0124), (y0 - .0116, LID - .0225)]
    strip(kit, "lid lip", cover, [(CX, y, z) for y, z in lip], .1240, .0034, lods, Vector((1., 0., 0.)), True, TOUCHED)["fr_number"] = own("copier lid " + form, 1)
    for x in (-.0620, .0620): block(kit, "lid lip end", cover, s.front(y0, CX + x, LID - .0150), (.0036, .0166, .0132), .0014, .0010, max(1, lv), lods, kind=TOUCHED, number=own("copier lid " + form, 1))
    for x in (-.1440, .1440):
        block(kit, "lid hinge", G, s.top(GLASS, CX + x, .2640), (.0540, .0360, .0480), .0060, .0040, lv, lods, (0., 0.))
        if lv == 0: s.cable(kit, "hinge pin", "Prop_Chrome", [Vector((CX + x + d, .2660, 1.1200)) for d in (-.0310, .0310)], .0046, 10, lods)
    if form == "B":
        # An original that nobody came back for looks out at the left.
        sheet = s.top(GLASS + .0008, CX, mid)
        paper(kit, "original", sheet, (-.2020, .0340), LETTER, 91.5, worn("Prop_PlasticWhite"), lods, lv, PAGE, own("copier original", 3), 0., .0022)


def desk(kit, form, lv, lods, B, G, K, art, profile, half):
    """The moulding with the panel. Its front edge is round, its ends are closed, the panel is a plate let into the slope."""
    n = (4, 1)[lv]
    bar(kit, "console", B, profile, CX - half, CX + half, .0060, lv, lods)
    # The plate carries the print; the keys stand on it, each a cap of its own.
    plate = (.4360, .1080)
    moulding(kit, "panel rim", G, console, hole(plate[0], plate[1], .0050, n), [(.0034, .0002), (.0030, .0014), (.0006, .0016), (0., .0010), (0., .0004)] if lv == 0 else [(.0034, .0002), (.0010, .0016), (0., .0004)], lods, wear=False)
    art.flat("panel", console, plate, (0., 0.), .0006)
    # Left of the panel a small cover lies over the pocket with the instruction cards.
    flap = lambda u, v, w=0.: console(u - .2640, v, w)
    panel(kit, "console cover", B, flap, box(.0640, .1000, .0040, n), .0010, .0007, lv, lods, holes=[(hole(.0220, .0050, .0024, n, (0., -.0400)), .0024, K, .0006)] if lv == 0 else ())
    top = lambda u, v, w=0.: console(u, v, w + .0006)
    scale = plate[0] / 2048.
    for name, (x, y, w, h, high, slot, round_) in KEYS.items():
        # Places are in pixels of the panel's picture, from its upper left corner.
        u, v, kw, kh = (x - 1024.) * scale, (plate[1] / scale / 2. - y) * scale, w * scale, h * scale
        finish = {"grey": G, "pale": worn("Prop_PlasticPutty"), "red": "Prop_PlasticRed", "art": ART}[slot]
        if lv > 0:
            art.flat(("key", name), top, (kw, kh), (u, v), .0004)
            continue
        outline = lambda d, a=(u, v), b=(kw, kh, round_): rounded(b[0] - 2. * d, b[1] - 2. * d, max(b[2] * min(b[0], b[1]) - d, 2e-5), 3 if b[2] > .2 else 2, a)
        cap = Body().rings([[top(p, q, high) for p, q in outline(.0011)], [top(p, q, high - .0005) for p, q in outline(.0005)], [top(p, q, 0.) for p, q in outline(0.)]])
        cap.fill(outline(.0011), [], top, high)
        cap.made(kit, "key", finish if finish != ART else G, lods, TOUCHED, own("copier key " + name, 0), wear=False)
        ring = Body().rings([[top(p, q, .0001) for p, q in outline(0.)], [top(p, q, .0001) for p, q in outline(-.0009)]])
        ring.made(kit, "key gap", "Prop_Rubber", lods, wear=False)
        face_(art, ("key", name), top, outline(.0013), (u, v), (kw, kh), high + .00012)
    # What people stuck on it.
    P = worn("Prop_PlasticWhite")
    front = s.front(-.3020, CX, 0.)
    paper(kit, "asset tag", front, (.2300, 1.0060), (.0340, .0130), {"A": .8, "B": -1.4}[form], P, lods, lv, TAG, own("copier tag " + form, 4))
    if form == "A": paper(kit, "note", lambda u, v, w=0.: console(u, v, w + .0010), (-.2640, .0100), (.0380, .0510), 4., P, lods, lv, NOTE, own("copier note", 2), .0060, .0004)
    service = {"A": (-.2150, 1.0070, .6), "B": (-.2200, 1.0060, -1.)}[form]
    art.flat("service", front, (.0900, .0230), service[:2], .0004, service[2])


def face_(art, cell, plane, outline, middle, size, out):
    """A print cut to the shape of a key."""
    corners = []
    for u, v in outline: corners.append((art.mesh.verts.new(plane(u, v, out)), art.at(cell, .5 + (u - middle[0]) / size[0], .5 + (v - middle[1]) / size[1])))
    centre = (art.mesh.verts.new(plane(middle[0], middle[1], out)), art.at(cell, .5, .5))
    for a, b in zip(corners, corners[1:] + corners[:1]): art.face([centre, a, b])


def tray(kit, form, lv, lods, G, K, art):
    """The tray for copies: a moulding with raised sides, ribs for the paper to slide on and a bay for the hand; then the copies."""
    a = math.radians(TILT)
    c, r = math.cos(a), math.sin(a)
    hx, hz = X0 - .0060, EXIT - .0200
    # u along the tray, away from the machine; v across it, towards the back; w up from it.
    bed = lambda u, v, w=0.: Vector((hx - u * c + w * r, v, hz + u * r + w * c))
    top = lambda u, v, w=0.: bed(-u, v, w)              # seen from above with the machine on the right
    long, wide = .2960, .3260
    n = (4, 1)[lv]
    plan = shape([(-long, -wide / 2.), (-.0040, -wide / 2.), (-.0040, wide / 2.), (-long, wide / 2.), (-long, .0560), (-long + .0760, .0440), (-long + .0760, -.0440), (-long, -.0560)], [.0220, .0030, .0030, .0220, .0120, .0260, .0260, .0120], (5, 2)[lv])
    body = Body()
    edge = .0016
    rings = s.bevel(top, plan, edge, (2, 1)[lv], .0030) + [[top(u, v, -.0030) for u, v in plan(0.)], [top(u, v, -.0036) for u, v in plan(.0010)]]
    body.rings(rings)
    body.fill(lambda d: plan(edge + d), [], top, .0030)
    body.fill(plan(.0010), [], lambda u, v, w=0.: top(u, v, -.0036 - w))
    body.made(kit, "copy tray", G, lods, None, own("copier tray", 1))
    for side in (-1., 1.):
        block(kit, "tray side", G, lambda u, v, w=0., q=side: top(-long / 2. + .0140 + u, q * (wide / 2. - .0030) + v, .0030 + w), (long - .0300, .0046, .0130), .0020, .0014, lv, lods, kind=TOUCHED)
    if lv == 0:
        for v in (-.1200, -.0900, -.0600, .0600, .0900, .1200): block(kit, "tray rib", G, lambda u, w_, w=0., q=v: top(u, q + w_, .0030 + w), (.2300, .0030, .0012), .0014, .0008, 2, lods, (-.1420, 0.))
        for v in (-.0300, 0., .0300): block(kit, "tray rib", G, lambda u, w_, w=0., q=v: top(u, q + w_, .0030 + w), (.1900, .0030, .0012), .0014, .0008, 2, lods, (-.1120, 0.))
    block(kit, "tray stop", G, lambda u, v, w=0.: top(-long + .0060 + u, v, .0030 + w), (.0050, .0440, .0180), .0020, .0014, max(1, lv), lods, (0., .1000))
    block(kit, "tray stop", G, lambda u, v, w=0.: top(-long + .0060 + u, v, .0030 + w), (.0050, .0440, .0180), .0020, .0014, max(1, lv), lods, (0., -.1000))
    # Its root lies against the flank, and two tongues reach through slots and carry it.
    block(kit, "tray root", G, lambda u, v, w=0.: Vector((hx + .0034 - w, -u, hz + .0020 + v)), (wide - .0200, .0150, .0040), .0030, .0014, max(1, lv), lods)
    for v in (-.1100, .1100): Body().fill(rounded(.0460, .0130, .0030, n, (v, hz - .0100)), [], s.left(X0 - .0020), .0003).made(kit, "tray slot", K, lods, wear=False)
    for v in (-.1100, .1100): block(kit, "tray tongue", G, lambda u, w_, w=0., q=v: top(u, q + w_, w), (.0220, .0340, .0060), .0040, .0016, max(1, lv), lods, (-.0060, 0.), -.0030)
    # Copies lie with their long edge to the machine, and no two of them exactly.
    count, mine = {"A": 5, "B": 1}[form], list(kit.parts)
    heap, dice = Heap(kit, "copies " + form), random.Random("copies " + form)
    if count > 1: heap.slab(LETTER, (0., 0.), 0., .0042)
    for k in range(count):
        last = k == count - 1
        lift = (lambda u, v: .0050 * max(0., -u - .18) ** 2 * 20.) if last and lv == 0 else 0.
        heap.slab(LETTER, (dice.gauss(0., .0026), dice.gauss(0., .0034)), dice.gauss(0., 1.1) + (2.5 if last else 0.), .0003, lift=lift)
    onto = Matrix.Translation(bed(.0120 + LETTER[0] / 2., 0., .0044)) @ Matrix.Rotation(a, 4, "Y")
    for part in [p for p in kit.parts if p not in mine]:
        part["fr_lods"] = lods
        part.data.transform(onto)

def copier(kit, form):
    use(kit)
    data = s.dress(kit, "Kit_Copier")
    B, G, K = (worn("Prop_Plastic" + c) for c in ("Beige", "Grey", "Black"))
    for lv, lods in ((0, "0"), (1, "1")):
        art = Print(at)
        low, top = base(kit, form, lv, lods, B, G, K)
        if form == "A":
            middle = (low + top) / 2.
            drawer(kit, "drawer 3", low, middle - .0020, 3, "ledger", lv, lods, B, K, art)
            drawer(kit, "drawer 2", middle + .0020, top, 2, "legal", lv, lods, B, K, art)
        engine(kit, form, lv, lods, B, G, K, art)
        scanner(kit, form, lv, lods, B, G, K, art)
        tray(kit, form, lv, lods, G, K, art)
        art.made(kit, "prints", ART, lods)
    stands(kit, ("page", "edges", "original"))
    s.fits(kit, data)


def build_Copier(kit): copier(kit, "A")
def build_Copier__B(kit): copier(kit, "B")
