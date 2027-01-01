"""Kit_FireAnnunciator: the steel cabinet on a guard's wall that names the zones of the fire alarm, about 1985, for the Unreal build only.

A back box of folded sheet, a door that covers its whole front with a dark gap between, a continuous hinge down the outside, a cam lock. Nine lamps in metal rings, each beside a plate of engraved laminate, and the green jewel of the mains. At the bottom the connector for the
steel tube that brings the wires. What is printed on the plates belongs to the game, so every plate stays where Unity's is and shows the same
piece of Prop_AnnunciatorLabel.
"""
import json
import math

from mathutils import Vector

import kitlib
import unreal_shapes as s
from unreal_machines import Print, screw
from unreal_machines_copier_prints import at as print_at
from unreal_machines_parts import box, panel
from unreal_shapes import Body, block, circle, rounded
from unreal_wear import TOUCHED, own, use, worn

MODELS = {"fire_annunciator": ("Kit_FireAnnunciator", "A")}
SMOOTH_ANGLE = 32.
LABEL, JEWEL, CHROME, DARK = "Prop_AnnunciatorLabel", "Prop_JewelGreen", "Prop_Chrome", "Prop_Rubber"
kitlib.register_slot(LABEL, (.56, .53, .44), .5)
kitlib.register_slot(JEWEL, (.02, .30, .10), .1)
W, H, MIDDLE = .380, .500, 1.500
DOOR = .0990                                            # how far the door's face stands from the wall


def annunciator(kit):
    use(kit)
    data = s.dress(kit, "Kit_FireAnnunciator")
    for name in ("station", "budget", "labelAtlas", "power"): kit.meta[name] = data[name]
    wide, high = data["labelAtlas"]["size"]
    cells = data["labelAtlas"]["cells"]

    def label_at(cell, u, v):
        x, y, w, h = cells[cell]
        return ((x + w * u) / wide, 1. - (y + h - h * v) / high)
    STEEL = worn("Prop_SteelBeige")
    face = s.front(0., 0., MIDDLE)
    for lv, lods in ((0, "0"), (1, "1"), (2, "2")):
        n = (4, 2, 1)[lv]
        art, lenses = Print(label_at), Print(print_at)
        block(kit, "back box", STEEL, face, (W, H, .0852), .0030, .0020, lv, lods)
        block(kit, "door gasket", DARK, face, (W - .0110, H - .0110, .0040), .0030, .0005, 2, lods, (0., 0.), .0840)
        panel(kit, "door", STEEL, face, box(W - .0036, H - .0036, .0040, n), .0120, .0024, lv, lods, DOOR - .0120, number=own("annunciator door", 0))
        # The hinge runs down the whole side: knuckles on a pin.
        x, y, sides = .1888, -.0866, (10, 6, 4)[lv]
        count = (15, 15, 1)[lv]
        ring = lambda r, z: [Vector((x + u, y + v, z)) for u, v in circle(r, sides)]
        for k in range(count):
            z0, z1 = MIDDLE - .236 + .472 * k / count + .0004, MIDDLE - .236 + .472 * (k + 1) / count - .0004
            Body().rings([ring(.0024, z1), ring(.0032, z1 - .0006), ring(.0032, z0 + .0006), ring(.0024, z0)] if lv == 0 else [ring(.0032, z1), ring(.0032, z0)], close=True).fill(circle(.0024 if lv == 0 else .0032, sides, (x, y)), [], s.top(z1)).made(kit, "hinge knuckle", STEEL, lods, wear=False)
        on = s.front(0.)
        turned = lambda at, rows, sides: [[on(at[0] + u, at[1] + v, w) for u, v in circle(r, sides)] for r, w in rows]
        # The lock: a ring, the plug in it a little deeper, a keyway.
        lock, sides = (-.1550, 1.5600), (24, 12, 6)[lv]
        rows = [(.0066, DOOR + .0036), (.0080, DOOR + .0040), (.0092, DOOR + .0030), (.0096, DOOR + .0012), (.0096, DOOR)] if lv == 0 else [(.0090, DOOR + .0036), (.0096, DOOR)]
        Body().rings(turned(lock, rows, sides)).made(kit, "lock ring", CHROME, lods, wear=False)
        if lv == 0: Body().rings(turned(lock, [(.0066, DOOR + .0036), (.0064, DOOR + .0024)], sides), inward=True).made(kit, "lock step", CHROME, lods, wear=False)
        Body().fill(circle(rows[0][0] - (.0002 if lv == 0 else 0.), sides, lock), [], on, DOOR + (.0024 if lv == 0 else .0036)).made(kit, "lock plug", CHROME, lods, wear=False)
        if lv < 2: Body().fill(rounded(.0016, .0082, .0006, 1, lock), [], on, DOOR + (.0026 if lv == 0 else .0038)).made(kit, "keyway", DARK, lods, wear=False)
        # Nine lamps and their plates.
        for k in range(9):
            at = (.1200, 1.6780 - .0340 * k)
            sides = (18, 10, 6)[lv]
            if lv < 2: Body().rings(turned(at, [(.0070, DOOR + .0030), (.0082, DOOR + .0040), (.0098, DOOR + .0032), (.0106, DOOR + .0012), (.0106, DOOR)] if lv == 0 else [(.0074, DOOR + .0036), (.0106, DOOR)], (28, 10)[lv])).made(kit, "lamp ring", CHROME, lods, wear=False)
            # The lens: frosted and ribbed, a low dome with a flat crown. No lamp burns behind it.
            dome = [(.0026, DOOR + .0076), (.0050, DOOR + .0068), (.0066, DOOR + .0052), (.0072, DOOR + .0028)] if lv == 0 else [(.0048, DOOR + .0068), (.0074, DOOR + .0030)]
            rings = [[(lenses.mesh.verts.new(on(u, v, w)), print_at("pilot", .5 + (u - at[0]) / .0150, .5 + (v - at[1]) / .0150)) for u, v in circle(r, sides, at)] for r, w in dome]
            lenses.face(rings[0])
            for a, b in zip(rings, rings[1:]):
                for i in range(sides): lenses.face([a[i], b[i], b[(i + 1) % sides], a[(i + 1) % sides]])
            plate(art, label_at, "strip%d" % (k + 1), on, (.0175, at[1]), (.1500, .0160), lv)
        # The mains jewel: a knurled ring and cut glass. It alone shines.
        jewel = (-.1300, 1.3650)
        sides = (24, 12, 6)[lv]
        Body().rings(turned(jewel, [(.0066, DOOR + .0042), (.0082, DOOR + .0052), (.0098, DOOR + .0044), (.0106, DOOR + .0020), (.0106, DOOR)] if lv == 0 else [(.0070, DOOR + .0046), (.0106, DOOR)], sides)).made(kit, "jewel ring", CHROME, lods, wear=False)
        cut = [(.0024, DOOR + .0104), (.0050, DOOR + .0088), (.0066, DOOR + .0046)] if lv < 2 else [(.0040, DOOR + .0100), (.0070, DOOR + .0046)]
        glass = Body().rings(turned(jewel, cut, (10, 8, 6)[lv]))
        glass.fill(circle(cut[0][0], (10, 8, 6)[lv], jewel), [], on, cut[0][1]).made(kit, "power jewel", JEWEL, lods, wear=False)
        plate(art, label_at, "power", on, (-.0800, 1.3650), (.0600, .0160), lv)
        art.made(kit, "label plates", LABEL, lods)
        lenses.made(kit, "lenses", "Prop_CopierPanel", lods)
        if lv == 0:
            for k, x in enumerate((-.0900, -.1200, -.1500)): screw(kit, lambda u, v, w=0.: on(u, v, DOOR + w), (x, 1.3200), .0040, lods, turn=.5 + 1.1 * k)
        # The connector of the steel tube: a lock nut with lugs inside the box's floor, a collar, the barrel with its set screw.
        y, sides = -.0205, (16, 8, 6)[lv]
        ring = lambda r, z, count=sides: [Vector((u, y + v, z)) for u, v in circle(r, count)]
        Body().rings([ring(.0132, 1.2506), ring(.0132, 1.2470), ring(.0122, 1.2462), ring(.0122, 1.2440)]).made(kit, "connector collar", CHROME, lods, wear=False)
        Body().rings([ring(.0108, 1.2446), ring(.0108, 1.2312), ring(.0102, 1.2302)], close=True).made(kit, "connector barrel", CHROME, lods, wear=False)
        if lv == 0: s.cable(kit, "set screw", CHROME, [Vector((.0096, y, 1.2370)), Vector((.0142, y, 1.2370))], .0026, 8, lods)
    s.fits(kit, data)


def plate(art, label_at, cell, plane, at, size, lv):
    """A plate of engraved laminate with a bevelled rim; its rim shows the border of its cell, as Unity's does."""
    w, h = size
    thick, rim = .0016, .0006
    place = lambda u, v: label_at(cell, .5 + (u - at[0]) / w, .5 + (v - at[1]) / h)
    spot = lambda u, v, o: (art.mesh.verts.new(plane(u, v, DOOR + o)), place(u, v))
    square = lambda d: [(at[0] + x * (w / 2. - d), at[1] + y * (h / 2. - d)) for x, y in ((1, -1), (1, 1), (-1, 1), (-1, -1))]
    d = rim if lv == 0 else 0.
    if lv < 2:
        rows = [(square(d), thick)] + ([(square(0.), thick - rim)] if lv == 0 else []) + [(square(0.), 0.)]
        for (a, za), (b, zb) in zip(rows, rows[1:]):
            for i in range(4): art.face([spot(*a[i], za), spot(*b[i], zb), spot(*b[(i + 1) % 4], zb), spot(*a[(i + 1) % 4], za)])
    art.face([spot(u, v, thick) for u, v in square(d)])


def build_FireAnnunciator(kit): annunciator(kit)
