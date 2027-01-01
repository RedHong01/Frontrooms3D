"""The map's doors and their frames for the Unreal build only: Unity's own, with what a joiner and a glazier leave on them.

Unity drew these from the trade's sections already (interact_door_da_common.py), and much hangs on them: the swing round the pivot 36 mm
from the jamb, the lock's sockets, the broken leaves and frames that take their place, and FrontRoomsDoorUse.h, which finds edges, bead and
mitres by their place. So every part of Unity's stays as it is, with its finish and its number, and these are added: the glazing tape round
the wired glass, the joints of bead and lite kit, the brads in the bead, the strike in the jamb with its screws, the screws that hold a
knocked-down steel frame, the plugs over its anchors, and the maker's label that every fire door has.

Unity's axes at a door: x through the wall, y up, z along the opening from the hinge; Blender's are -x, z, -y.
"""
import math

import kitlib
import unreal_shapes as s
from unreal_building import Body, unity
from unreal_shapes import rounded, tell
from unreal_wear import use

MODELS = {"interact_door_leaf_veneer_da": ("Kit_DoorLeaf_Veneer_DA", "A"), "interact_door_leaf_veneer_oak_da": ("Kit_DoorLeaf_Veneer_Oak_DA", "A"),
          "door_leaf_steel_louvre_da": ("Kit_DoorLeaf_SteelLouvre_DA", "A"), "interact_door_leaf_steel_da": ("Kit_DoorLeaf_Steel_DA", "A"),
          "interact_door_leaf_steel_run_da": ("Kit_DoorLeaf_SteelRun_DA", "A"), "interact_door_leaf_ward_da": ("Kit_DoorLeaf_Ward_DA", "A"),
          "interact_door_frame_steel_da": ("Kit_DoorFrame_Steel_DA", "A"), "interact_door_frame_wood_da": ("Kit_DoorFrame_Wood_DA", "A"),
          "door_louvre_f12": ("Kit_DoorLouvre_F12", "A"), "interact_door_lite_exit": ("Kit_DoorLite_Exit", "A"), "door_leaf_steel_louvre_locked_da": ("Kit_DoorLeaf_SteelLouvreLocked_DA", "A"), "rc_door_leaf_tall": ("Kit_DoorLeaf_ReceptionTall_DA", "A"), "rc_door_leaf_tall_p": ("Kit_DoorLeaf_ReceptionTallP_DA", "A"),
          "rc_door_leaf": ("Kit_DoorLeaf_Reception_DA", "A"), "rc_door_leaf_p": ("Kit_DoorLeaf_ReceptionP_DA", "A"),
          "interact_window_frame_wood": ("Kit_WindowFrame_Wood", "A"), "interact_window_frame_steel": ("Kit_WindowFrame_Steel", "A")}
SMOOTH_ANGLE, REFINE = 35., False
SLOTS, VARIANTS = {}, {"Kit_WindowFrame_Steel": {"Kit_WindowFrame_Steel_Enamel": {"Prop_SteelBrown": "Door_Enamel"}}}
TAPE, DARK, CHROME = "Prop_Rubber", "Prop_PlasticBlack", "Prop_Chrome"
LITE = (.400, 1.524, .254, .762)                     # the glass one sees: middle along the opening and up, width, height
BEAD = ((0., .0095), (.0006, .0103), (.0146, .0274), (.0152, .0280), (.0184, .0280), (.0190, .0274), (.0190, .0221))
KIT = ((0., .0215), (.0030, .0245), (.0170, .0245), (.0190, .0225), (.0190, .0221))


def sides(depth):
    """The two faces of a leaf, and which way the opening runs as one looks at each."""
    return (s.left(-depth), 1.), (s.right(depth), -1.)


def strip(body, plane, pairs):
    """A narrow band through pairs of points (right, up, out)."""
    ahead = plane(0., 0., 1.) - plane(0., 0., 0.)
    rows = [[body.mesh.verts.new(plane(*p)) for p in pair] for pair in pairs]
    for a, b in zip(rows, rows[1:]):
        face = body.mesh.faces.new((a[0], b[0], b[1], a[1]))
        face.normal_update()
        if face.normal.dot(ahead) < 0.: face.normal_flip()


def screw(kit, plane, at, radius, turn, slot, lods="0", sides_=14, high=.0011):
    """A round head with a slot, sitting on a face."""
    ring = lambda r, o: [plane(u, v, o) for u, v in s.circle(r, sides_, at)]
    Body().rings([ring(radius * .38, high), ring(radius * .74, high * .74), ring(radius, -.0002)]).fill(s.circle(radius * .38, sides_, at), [], plane, high).made(kit, "screw", slot, lods, wear=False)
    c, k = math.cos(turn), math.sin(turn)
    groove, half = Body(), radius * .11
    strip(groove, plane, [[(at[0] + a * c - b * k, at[1] + a * k + b * c, o) for b in (-half, half)] for a, o in ((-.82 * radius, high * .58), (-.38 * radius, high * 1.05), (.38 * radius, high * 1.05), (.82 * radius, high * .58))])
    groove.made(kit, "screw slot", DARK, lods, wear=False)


def glazing(kit, lite, section, brads, lods="0"):
    z, y, w, h = lite
    for plane, way in sides(0.):
        at, tape = (way * z, y), Body()
        line = lambda d: rounded(w + 2. * d, h + 2. * d, .0006, 1, at)
        # The tape stands a little proud of the bead, cut with a knife.
        tape.rings([[plane(u, v, o) for u, v in line(d)] for d, o in ((-.0021, .0035), (-.0017, .0046), (.0004, .0047))], inward=True)
        for quad in tape.mesh.faces: quad.normal_update()
        tape.made(kit, "glazing tape", TAPE, lods, wear=False)
        joints = Body()
        for sx in (-1., 1.):
            for sy in (-1., 1.):
                side = (-sy * .00018, sx * .00018)
                strip(joints, plane, [[(at[0] + sx * (w / 2. + d) + k * side[0], at[1] + sy * (h / 2. + d) + k * side[1], o + .0003) for k in (-1., 1.)] for d, o in section])
        joints.made(kit, "mitre joints", TAPE, lods, wear=False)
        if not brads: continue
        pins = Body()
        for k in range(4):
            for sx in (-1., 1.): pins.fill(s.circle(.0009, 6, (at[0] + sx * (w / 2. + .0168), at[1] + h * (k - 1.5) / 3.7 + .006 * sx)), [], plane, .0283)
        for sx in (-.28, .30):
            for sy in (-1., 1.): pins.fill(s.circle(.0009, 6, (at[0] + sx * w, at[1] + sy * (h / 2. + .0168))), [], plane, .0283)
        pins.made(kit, "brads", TAPE, lods, wear=False)


def leaf(script, section, brads):
    def build(kit):
        unity(kit, script)
        glazing(kit, LITE, section, brads)
    return build


build_DoorLeaf_Veneer_DA = leaf("interact_door_leaf_veneer_da", BEAD, True)
build_DoorLeaf_Veneer_Oak_DA = leaf("interact_door_leaf_veneer_oak_da", BEAD, True)
build_DoorLeaf_SteelLouvre_DA = leaf("door_leaf_steel_louvre_da", KIT, False)
build_DoorLeaf_SteelLouvreLocked_DA = leaf("door_leaf_steel_louvre_locked_da", KIT, False)
build_DoorLeaf_Steel_DA = leaf("interact_door_leaf_steel_da", KIT, False)


def measured(script):
    """A leaf with a steel kit whose glass is not where the others have it: its own notes say where."""
    def build(kit):
        unity(kit, script)
        z0, z1, y0, y1 = kit.meta["liteRect"]
        glazing(kit, ((z0 + z1) / 2., (y0 + y1) / 2., z1 - z0, y1 - y0), KIT, False)
    return build


build_DoorLite_Exit = measured("interact_door_lite_exit")          # the narrow light of the door to the stair
build_DoorLeaf_SteelRun_DA, build_DoorLeaf_Ward_DA = measured("interact_door_leaf_steel_run_da"), measured("interact_door_leaf_ward_da")
build_DoorLeaf_ReceptionTall_DA, build_DoorLeaf_ReceptionTallP_DA = measured("rc_door_leaf_tall"), measured("rc_door_leaf_tall_p")
build_DoorLeaf_Reception_DA, build_DoorLeaf_ReceptionP_DA = measured("rc_door_leaf"), measured("rc_door_leaf_p")


# ---------------------------------------------------------------- the frames
HINGE, LATCH = s.front(-.002), s.back(-.998)          # the faces of the opening that the leaf's edges meet


def strike(kit, metal, height, middle, latch):
    """A flat strike let into the jamb: the hole for the latch, two screws."""
    at = (0., middle)
    plate = Body()
    line = lambda d: rounded(.0312 - 2. * d, height - 2. * d, .0030 - d, 3, at)
    plate.rings([[LATCH(u, v, o) for u, v in line(d)] for d, o in ((.0005, 0.), (.0001, -.0003), (0., -.0012))])
    hole = s.hole(.0150, .0280, .0025, 3, (0., latch))
    plate.rings([[LATCH(u, v, o) for u, v in hole(d)] for d, o in ((.0007, 0.), (.0002, -.0003), (0., -.0013))], inward=True)
    plate.fill(line(.0005), [hole(.0007)], LATCH)
    plate.made(kit, "strike", metal, "0", wear=False)
    Body().fill(hole(.0001), [], LATCH, -.00125).made(kit, "strike hole", DARK, "0", wear=False)
    for k, v in enumerate((-1., 1.)): screw(kit, LATCH, (0., middle + v * (height / 2. - .0105)), .0038, .7 + 1.9 * k, metal, high=.0007)


def label(kit, plane, at, metal):
    """The stamped plate of a fire door's maker, held by two drive pins."""
    u, v = at
    w, h = .0190, .0800
    line = lambda d: rounded(w - 2. * d, h - 2. * d, .0022 - d, 2, at)
    Body().rings([[plane(a, b, o) for a, b in line(d)] for d, o in ((.0004, .0006), (0., .0003), (0., 0.))]).fill(line(.0004), [], plane, .0006).made(kit, "label", metal, "0", wear=False)
    upright = lambda a, b, o=0.: plane(u - b, v + a, o)
    for text, size, up in (("FIRE DOOR FRAME", .0050, .0030), ("RATING 3/4 HR", .0036, -.0044)):
        s.letters(kit, "label words", text, size, upright, DARK, "0", at=(0., up), out=.0009, spacing=1.05, resolution=1)
    for end in (-1., 1.):
        ring = lambda r, o: [plane(a, b, o) for a, b in s.circle(r, 8, (u, v + end * .0362))]
        Body().rings([ring(.0009, .0013), ring(.0016, .0006)]).fill(s.circle(.0009, 8, (u, v + end * .0362)), [], plane, .0013).made(kit, "label pin", metal, "0", wear=False)


def build_DoorFrame_Steel_DA(kit):
    steel = "Prop_SteelBrown"
    unity(kit, "interact_door_frame_steel_da")
    # No strike: the pocket in the jamb is for the ones that the game mounts there (Kit_Lock_StrikeMortise_DA, Kit_Lock_StrikeBored_DA).
    for k, plane in enumerate((HINGE, LATCH)):
        for j, x in enumerate((-.052, .052)):
            screw(kit, plane, (x, .058), .0046, .4 + 1.1 * k + 2.3 * j, steel)
            ring = lambda r, o: [plane(a, b, o) for a, b in s.circle(r, 16, (x, 1.985))]
            Body().fill(s.circle(.0080, 16, (x, 1.985)), [], plane, .0003).made(kit, "plug seat", DARK, "0", wear=False)
            Body().rings([ring(.0030, .0014), ring(.0062, .0011), ring(.0073, .0003)]).fill(s.circle(.0030, 16, (x, 1.985)), [], plane, .0014).made(kit, "anchor plug", steel, "0", wear=False)
    label(kit, HINGE, (.0300, 1.560), CHROME)


def build_DoorFrame_Wood_DA(kit):
    unity(kit, "interact_door_frame_wood_da")
    strike(kit, "Prop_Brass", .1230, 1.000, 1.000)
    # The saddle is screwed down through its crown.
    floor = s.top(.012)
    for k, z in enumerate((.16, .50, .84)): screw(kit, floor, (0., -z), .0044, .9 + 1.3 * k, "Prop_Brass", high=.0006)


# ---------------------------------------------------------------- the louvre of a service door
def build_DoorLouvre_F12(kit):
    """Unity's blades and flanges, with the screws and the joints of the frame. Here the leaf lies across: -y and +y are its faces."""
    unity(kit, "door_louvre_f12")
    import door_pair_common as pair
    low, high, w, h, face = -pair.KIT_TOP, pair.KIT_TOP, .2920, .4444, pair.KIT_FACE
    line = pair.steel_section(0)[1:6]                 # from the glass outwards: how high the frame stands over the middle of the leaf
    def above(d):
        """The height of the frame over its flat top, d metres in from its outer edge."""
        for (a, x), (b, y) in zip(line, line[1:]):
            if a <= face - d <= b: return x + (y - x) * (face - d - a) / (b - a) - pair.KIT_TOP
        return line[0][1] - pair.KIT_TOP
    for plane in (s.front(low), s.back(high)):
        joints = Body()
        for sx in (-1., 1.):
            for sy in (-1., 1.):
                side = (-sy * .0002, sx * .0002)
                strip(joints, plane, [[(sx * (w / 2. - d) + k * side[0], sy * (h / 2. - d) + k * side[1], above(d) + .0003) for k in (-1., 1.)] for d in [.0004] + [face - a for a, _ in line[::-1][1:-1]] + [face - .0006]])
        joints.made(kit, "mitre joints", DARK, "0", wear=False)
    for k, (u, v) in enumerate([(x, y) for x in (-.1365, .1365) for y in (-.150, 0., .150)] + [(0., -.2127), (0., .2127)]): screw(kit, s.front(low), (u, v), .0030, .5 + 1.37 * k, "Painted_Metal", high=.0009)


# ---------------------------------------------------------------- the inside windows of the map
def window(script, brads):
    """Unity's frame, with the glazier's work: compound pressed into the corner between glass and stop with a thumb, and the brads that hold
    the wooden stops. The pane, its pocket and the clear opening are the breaking glass's and stay as they are."""
    def build(kit):
        import random
        unity(kit, script, far=.45)
        luck = random.Random(script)
        w, low, high = .6835, .3665, 1.9835                # the sight line: where the stops end
        middle, h = (low + high) / 2., (high - low) / 2.
        for plane in (s.front(0., 0., middle), s.back(0., 0., middle)):
            gum = Body()
            for c, n, half, off in ((1., 0., w, h), (0., 1., h, w), (-1., 0., w, h), (0., -1., h, w)):
                steps, rows = 26, []
                for k in range(steps + 1):
                    a, creep = half * (2. * k / steps - 1.), .0021 + luck.uniform(-.0007, .0009)
                    end = abs(a) > half - .004
                    point = lambda d, o, a=a: plane((a - math.copysign(max(d, 0.), a) * (1. if abs(a) >= half - 1e-6 else 0.)) * c + n * (off - d), (a - math.copysign(max(d, 0.), a) * (1. if abs(a) >= half - 1e-6 else 0.)) * n - c * (off - d), o)
                    rows.append([gum.mesh.verts.new(p) for p in (point(-.0006, .0074), point(.0004, .0066 + luck.uniform(-.0003, .0003)), point(creep * .55, .0047), point(creep, .0035))])
                ahead = plane(0., 0., 1.) - plane(0., 0., 0.)
                for p, q in zip(rows, rows[1:]):
                    for i in range(3):
                        face = gum.mesh.faces.new((p[i], p[i + 1], q[i + 1], q[i]))
                        face.normal_update()
                        if face.normal.dot(ahead) < 0.: face.normal_flip()
            tell(gum.made(kit, "glazing compound", TAPE, "0", wear=False))["fr_lod1_drop"] = True
            if not brads: continue
            pins = Body()
            for sign in (-1., 1.):
                for k in range(7): pins.fill(s.circle(.0010, 6, (sign * (w + .0094), h * (k - 3.) / 3.15 + luck.uniform(-.015, .015))), [], plane, .0223)
                for k in range(6): pins.fill(s.circle(.0010, 6, (w * (k - 2.5) / 2.7 + luck.uniform(-.015, .015), sign * (h + .0094))), [], plane, .0223)
            pins.made(kit, "brads", TAPE, "0", wear=False)["fr_lod1_drop"] = True
    return build


build_WindowFrame_Wood, build_WindowFrame_Steel = window("interact_window_frame_wood", True), window("interact_window_frame_steel", False)
