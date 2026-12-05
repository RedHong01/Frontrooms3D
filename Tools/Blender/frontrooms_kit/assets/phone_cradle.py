"""Kit_PhoneCradle: the drop-in desk cradle of the charging set (player_phone.md section 6; the game-visual line's).

In the style of the empty two-way-radio charger on the security counter (Kit_RadioCharger: a black base with soft
bevels, a grey well insert, chrome contacts, a round lamp) and of the period's own drop-in chargers (R1: MicroTAC II
Intellicharge, a desk cradle and a separate plug-in transformer; RED = charging, GREEN = charged). A flat foot and a
pod tilted back 15 degrees, so the docked phone's screen faces up toward a standing player; the phone drops into the
pod's well (sized for Kit_Phone_Handset: 66 x 24 mm shell plus the 11 mm pack). On the pod's front the maker's plate
(40 x 7 mm, grey) carries its print, HALVERSON VISITOR (slot Print_PhoneCradlePlate, a decal quad over the plate's flat
face: closeup_brief.md 2.5; a stand-in until the graphic line's art). Two lenses on the foot, red (left,
charging) and green (right, charged), modelled unlit (Prop_SlideLensRed / Green): FrontRoomsPhoneCharger swaps in
Prop_LEDRed / Prop_LEDGreen while lit; this kit keeps both lenses in its far level too (a plain six-sided cap each,
build_parts(far_lamps=True)), so a docked set seen from past its second level, down a stairwell or at a low level-of-
detail setting, still shows which lamp is lit (the found set's kit keeps its unlit lenses out of that level). The lead
leaves the back (anchor "cord_in"; the runtime draws the lead).

Anchors: "seat" (where the phone's origin sits), "seat_up" and "seat_front" (seat + 0.1 m along the phone's up and
front: the runtime builds the phone's rotation from them), "cord_in", "base".
ORIGIN: the floor under the cradle's centre, front to -Y. No collider.
"""

import math

import kitlib
import _phone_common as pc

NAME = "Kit_PhoneCradle"
LODS = None
SMOOTH_ANGLE = 40.0

BODY = "Prop_PlasticBlack"
WELL = "Prop_PlasticGrey"
PLATE = "Print_PhoneCradlePlate"         # the plate's print (Resources/Print/PhoneCard/phone_cradle_plate, 640 x 112)
MARK, MARK_BEVEL = (0.040, 0.0005, 0.0070), 0.0002

TILT = 15.0
FOOT = (0.096, 0.118, 0.018)
POD = (0.080, 0.050, 0.056)            # x, depth, height in the pod's tilted frame
COLLAR_H = 0.014
OPEN = (0.069, 0.0375)                 # the well's opening (x, depth)
PHONE_Y = 0.0052                       # the phone's origin sits this far in front of the opening's centre


def _frame():
    """The pod's tilted frame: up u and back t (Blender space)."""
    a = math.radians(TILT)
    u = (0.0, math.sin(a), math.cos(a))
    t = (0.0, math.cos(a), -math.sin(a))
    return u, t


def _add(p, v, s):
    return (p[0] + v[0] * s, p[1] + v[1] * s, p[2] + v[2] * s)


def register():
    """The plate print's slot (Unity: Resources/Surfaces/Print_PhoneCradlePlate.mat; the colour is the preview's)."""
    kitlib.register_slot(PLATE, colour=(0.22, 0.22, 0.22), roughness=0.55)


def build_parts(kit, levels_lod=True, far_lamps=False):
    """The cradle's parts; returns its anchors (Blender space) for kits that reuse it. far_lamps: each lens also in the
    far level, as a six-sided cap of the same size and slot (FrontRoomsPhoneCharger lights the lenses by slot on every
    level)."""
    lv = pc.lv if levels_lod else (lambda o, s: o)
    register()
    u, t = _frame()
    # The foot: a low plate with a soft front edge.
    foot_c = (0.0, 0.004, FOOT[2] / 2)
    lv(kit.box(FOOT, foot_c, BODY, bevel=0.0060, segments=3, name="foot"), "0")
    lv(kit.box(FOOT, foot_c, BODY, bevel=0.0050, segments=1, name="foot_lod12"), "12")
    # The pod: its top (the well floor) at O, tilted back; its lower part buried in the foot.
    o = (0.0, 0.016, 0.0615)
    pod_c = _add(o, u, -POD[2] / 2)
    lv(kit.box(POD, pod_c, BODY, bevel=0.0060, segments=3, rot=(-TILT, 0, 0), name="pod"), "0")
    lv(kit.box(POD, pod_c, BODY, bevel=0.0050, segments=1, rot=(-TILT, 0, 0), name="pod_lod12"), "12")
    # The maker's mark on the pod's front: the raised grey plate and its print (HALVERSON VISITOR, the narrative line's
    # words). The print is a decal quad over the plate's flat face (the plate less its 0.2 mm chamfer), 0.1 mm proud of
    # it; its UVs crop the print's outer 0.2 mm, which lies under the chamfer, so the 16 px/mm art keeps its scale.
    mark_c = _add(_add(pod_c, t, -(POD[1] / 2 + 0.0002)), u, 0.0095)
    lv(kit.box(MARK, mark_c, WELL, bevel=MARK_BEVEL, segments=1, rot=(-TILT, 0, 0), name="mark"), "01")
    cu, cv = MARK_BEVEL / MARK[0], MARK_BEVEL / MARK[2]
    plate = kit.quad(MARK[0] - 2 * MARK_BEVEL, MARK[2] - 2 * MARK_BEVEL, _add(mark_c, t, -(MARK[1] / 2 + 0.0001)), PLATE,
                     facing="-y", name="plate", uv="decal", uv_rect=(cu, cv, 1.0 - cu, 1.0 - cv))
    plate.rotation_mode = "XYZ"
    plate.rotation_euler = (math.radians(-TILT), 0.0, 0.0)
    lv(plate, "01")
    # The collar round the well (a frame whose depth runs along u), the grey insert on the well floor.
    collar_c = _add(o, u, COLLAR_H / 2 - 0.0010)
    lv(kit.frame((POD[0], POD[1]), OPEN, COLLAR_H + 0.002, collar_c, BODY, bevel=0.0030, segments=3,
                 rot=(90 - TILT, 0, 0), name="collar"), "0")
    lv(kit.frame((POD[0], POD[1]), OPEN, COLLAR_H + 0.002, collar_c, BODY, bevel=0.0025, segments=1,
                 rot=(90 - TILT, 0, 0), name="collar_lod1"), "1")
    insert_c = _add(o, u, -0.0005)
    lv(kit.box((OPEN[0] + 0.001, OPEN[1] + 0.001, 0.003), insert_c, WELL, bevel=0.0006, segments=1, rot=(-TILT, 0, 0),
               name="insert"), "01")
    seat = _add(_add(o, u, 0.0012), t, -PHONE_Y)
    for x in (-0.010, 0.010):
        kit.box((0.0060, 0.0080, 0.0016), (x, seat[1], seat[2] - 0.0002), "Prop_Chrome", bevel=0.0004, segments=1,
                rot=(-TILT, 0, 0), name="contact")
    # The two lenses on the foot, in front of the pod.
    for x, lens, name in ((-0.014, "Prop_SlideLensRed", "led_red"), (0.014, "Prop_SlideLensGreen", "led_green")):
        lv(kit.cylinder(0.0028, 0.0030, (x, -0.040, FOOT[2] + 0.0012), lens, verts=20, bevel=0.0008, segments=2,
                        name=name), "01")
        if far_lamps and levels_lod:
            lv(kit.cylinder(0.0028, 0.0030, (x, -0.040, FOOT[2] + 0.0012), lens, verts=6, bevel=0.0, name=name + "_lod2"),
               "2")
        lv(kit.cylinder(0.0042, 0.0012, (x, -0.040, FOOT[2] + 0.0002), WELL, verts=20, bevel=0.0003, segments=1,
                        name=name + "_bezel"), "0")
    # The lead's grommet at the back.
    lv(kit.cylinder(0.0035, 0.0080, (0.0, FOOT[1] / 2 + 0.004 + 0.002, 0.0090), BODY, verts=12, rot=(90, 0, 0),
                    bevel=0.0006, segments=1, name="grommet"), "01")
    anchors = {
        "seat": seat,
        "seat_up": _add(seat, u, 0.1),
        "seat_front": _add(seat, t, -0.1),
        "cord_in": (0.0, FOOT[1] / 2 + 0.004 + 0.006, 0.0090),
        "led_red": (-0.014, -0.040, FOOT[2] + 0.003),
        "led_green": (0.014, -0.040, FOOT[2] + 0.003),
    }
    return anchors


def build(kit):
    pc.register()
    for name, pos in build_parts(kit, far_lamps=True).items():
        kit.anchor(name, pos)
    kit.anchor("base", (0.0, 0.0, 0.0))
    kit.no_collider()
    kit.tag("phone_cradle", "desk_top")
    kit.meta["lodDistances"] = [1.5, 4.0, 16.0]
    kit.meta["budget"] = [2500, 600, 150]
    kit.meta["standIn"] = True
    kit.meta["printArt"] = ("STAND-IN plate print (HALVERSON VISITOR, TeX Gyre Heros Bold) until \u5e73\u9762\u89c6\u89c9 "
                            "delivers: structures_assets/kits/player_phone/research/closeup/closeup_brief.md")
