"""Kit_Phone_Handset: the HALVERSON VISITOR, the phone the player carries, body A of A74 (player_phone.md section 1;
the game-visual line's model, the narrative line's name and marks: research/narrative/97_player_phone.md section 2).

A fictional maker's handset of about 1990 carrying a bigger screen than real 1990 handsets had (research R1: real ones
showed one or two lines; a tall yellow-green backlit STN is the period-true form of a deliberate fiction, and the
prototype smart handsets of 1992 already had tall monochrome screens). The screen is portrait 3 : 4 because the
interaction line's layout is (research/interaction/phone/20_design.md D7, D8: status line on top, MAP NOTES DOCS soft
keys at the foot, ten lines at XAG 101 size), and because at the same legible height a portrait screen hides about a
third less of the view than a 4 : 3 landscape one: the phone is raised while walking and the look stays live.

Proportions from R1's table (the Ericsson GH172 is 173 x 65 x 33 mm, the Nokia 1011 195 x 60 x 45): 188 x 66 x 35 with
the pack, the battery forming the back (MicroTAC II). The antenna is a whip pushed down into the body: only its knob
shows, so nothing rises over the middle of the view when the phone is up, and a retracted antenna fits a phone that
never finds a base station (`NO SVC`). Earpiece slots on the top band, the HALVERSON word mark on the screen's top
frame, VISITOR small under the screen (both blank plates until the graphic line prints them), three dark soft keys
under the screen (the layout's MAP NOTES DOCS), two wide call keys, the dial on light keys, a small dark infrared window
on the top edge (the receiver the ceiling markers and the plans' windows talk to), two charging contacts underneath.

The screen: 144 x 192 dots at 0.2917 mm (42 x 56 mm active) in a 46 x 60 mm window, recessed 1.4 mm in a raised
surround with a deeper top frame; FrontRooms/PhoneLCD draws the panel quad. Anchors "lcd", "lcd_active_tr",
"lcd_window_tr", tag lcd_dots_144x192. In the game the active area frames the interaction line's ScreenRect.

ORIGIN: the floor under the phone standing upright (bottom end on z = 0), front (screen) to -Y. No collider.
In hand FrontRoomsPhoneBody draws LOD0 at a fixed size; docked, the world draws the LODs (hand-built, kitlib P-1b):
  LOD0 (in hand, 0.28 m): bevelled shell and keys, earpiece slots, rocker, latch, microphone, contacts;
  LOD1 (from 1.2 m): two-segment shell, flat keys with their legends, a plain knob;
  LOD2 (from 3.5 m): one-segment shell and pack, the screen, the keypad as one grey plate, a six-sided knob.
"""

import kitlib
import _phone_common as pc

NAME = "Kit_Phone_Handset"
LODS = None
SMOOTH_ANGLE = 38.0

BODY = "Prop_PhonePlastic"
RUBBER = "Prop_Rubber"
KEYS = "Prop_PhoneKeys"
BADGE = "Prop_PlasticGrey"
IR = "Prop_GlassCRT"
METAL = "Prop_Chrome"

W, D, H = 0.066, 0.024, 0.188            # the shell (x across, y deep, z tall)
YF = -D / 2                              # the shell's front face
DOTS = (144, 192)   # PHONE_SCREEN_SPEC.md section 3: one grid on every platform, a dot 0.2917 mm
ACT = (0.042, 0.056)   # the active area, 42 x 56 mm
WIN = (ACT[0] + 0.004, ACT[1] + 0.004)   # the window: 2 mm of unlit panel round the active area
TOP_BAND = 0.0080                        # shell face above the surround (earpiece)
FRAME_TOP, FRAME = 0.0045, 0.0030        # the surround's top frame (word mark) and its other sides
SUR = (WIN[0] + 2 * FRAME, WIN[1] + FRAME_TOP + FRAME)
SUR_TOP = H - TOP_BAND
ZW = SUR_TOP - FRAME_TOP - WIN[1] / 2    # the window's centre
SUR_DZ = (SUR_TOP - SUR[1] / 2) - ZW     # the surround's centre above the window's
RAISE, RECESS = 0.0024, 0.0014
PLATE = 0.0008                           # the key plate over the shell's face
BAT_H = 0.130


def build(kit):
    pc.register()
    lv = pc.lv

    # Shell and battery (the battery is most of the back, MicroTAC II style).
    lv(kit.box((W, D, H), (0, 0, H / 2), BODY, bevel=0.0035, segments=5, name="shell"), "0")
    lv(kit.box((W, D, H), (0, 0, H / 2), BODY, bevel=0.0035, segments=2, name="shell_lod1"), "1")
    lv(kit.box((W, D, H), (0, 0, H / 2), BODY, bevel=0.0030, segments=1, name="shell_lod2"), "2")
    bat = ((0.060, 0.0112, BAT_H), (0, D / 2 + 0.0056 - 0.0009, 0.013 + BAT_H / 2))
    lv(kit.box(bat[0], bat[1], BODY, bevel=0.0032, segments=4, name="battery"), "0")
    lv(kit.box(bat[0], bat[1], BODY, bevel=0.0030, segments=1, name="battery_lod12"), "12")
    kit.box((0.016, 0.0030, 0.0042), (0, D / 2 + 0.0112 - 0.0017, 0.013 + BAT_H + 0.0012), BADGE, bevel=0.0008,
            segments=2, name="latch")

    # The screen, and the word mark on its top frame (HALVERSON; a blank plate until it is printed).
    ys, _ = pc.lcd_block(kit, BODY, 0.0, ZW, YF, WIN, ACT, SUR, RAISE, RECESS, DOTS, surround_dz=SUR_DZ)
    lv(kit.box((0.0200, 0.0005, 0.0026), (0, ys - 0.00022, SUR_TOP - FRAME_TOP / 2), BADGE, bevel=0.0002, segments=1,
               name="wordmark"), "01")

    # Earpiece slots on the top band (clear of the shell's 3.5 mm edge round), the infrared window on the top edge.
    for k, z in enumerate((H - 0.0044, H - 0.0059)):
        kit.box((0.0140, 0.0004, 0.0009), (0, YF - 0.00012, z), RUBBER, bevel=0.0002, segments=1, name="ear%d" % k)
    lv(kit.box((0.0150, 0.0080, 0.0012), (-0.0125, -0.0010, H + 0.0004), IR, bevel=0.0004, segments=2, name="ir_window"),
       "01")

    # Under the screen: VISITOR (blank plate), the key plate, three dark soft keys, two wide call keys, the dial.
    sur_bottom = SUR_TOP - SUR[1]
    lv(kit.box((0.0120, 0.0006, 0.0021), (0, YF - 0.0003, sur_bottom - 0.0030), BADGE, bevel=0.0002, segments=1,
               name="model_mark"), "01")
    plate_top = sur_bottom - 0.0052
    plate_bottom = 0.044
    plate = ((0.058, PLATE + 0.0004, plate_top - plate_bottom),
             (0, YF - (PLATE + 0.0004) / 2 + 0.0002, (plate_top + plate_bottom) / 2))
    lv(kit.box(plate[0], plate[1], BODY, bevel=0.0006, segments=2, name="plate"), "01")
    cols = (-0.0185, 0.0, 0.0185)
    z_soft = plate_top - 0.0050
    for i, x in enumerate(cols):
        pc.key(kit, x, z_soft, 0.0140, 0.0050, 0.0020, YF - PLATE, RUBBER, name="soft%d" % i, levels="0")
        pc.key(kit, x, z_soft, 0.0140, 0.0050, 0.0020, YF - PLATE, RUBBER, bevel=0.0, name="soft%d_lod1" % i, levels="1")
    z_call = z_soft - 0.0095
    for i, x in enumerate((-0.0135, 0.0135)):
        pc.key(kit, x, z_call, 0.0195, 0.0072, 0.0024, YF - PLATE, KEYS, rect=pc.dial_blank_rect(), name="call%d" % i,
               levels="0")
        pc.key(kit, x, z_call, 0.0195, 0.0072, 0.0024, YF - PLATE, KEYS, rect=pc.dial_blank_rect(), bevel=0.0,
               name="call%d_lod1" % i, levels="1")
    rows_z = [z_call - 0.0110 - k * 0.0118 for k in range(4)]
    for r, z in enumerate(rows_z):
        for c, x in enumerate(cols):
            rect = pc.dial_rect(r, c)
            pc.key(kit, x, z, 0.0125, 0.0085, 0.0024, YF - PLATE, KEYS, rect=rect, name="d%d%d" % (r, c), levels="0")
            pc.key(kit, x, z, 0.0125, 0.0085, 0.0024, YF - PLATE, KEYS, rect=rect, bevel=0.0,
                   name="d%d%d_lod1" % (r, c), levels="1")
    # LOD2: the keypad as one grey plate (light keys and dark gaps average to grey from 3.5 m).
    kp_top, kp_bottom = z_call + 0.0040, rows_z[-1] - 0.0045
    lv(kit.box((0.052, 0.0016, kp_top - kp_bottom), (0, YF - PLATE - 0.0008, (kp_top + kp_bottom) / 2), BADGE,
               bevel=0.0, name="keypad_lod2"), "2")

    # Microphone slots, the volume rocker on the left side, two charging contacts on the bottom end (the cradle's).
    for k, x in enumerate((-0.0040, 0.0, 0.0040)):
        kit.box((0.0009, 0.0004, 0.0042), (x, YF - 0.00012, 0.0140), RUBBER, bevel=0.0002, segments=1, name="mic%d" % k)
    kit.box((0.0014, 0.0070, 0.0170), (-W / 2 - 0.0004, -0.001, 0.1320), RUBBER, bevel=0.0005, segments=2, name="rocker")
    for k, x in enumerate((-0.0080, 0.0080)):
        kit.box((0.0050, 0.0030, 0.0004), (x, -0.0020, -0.00012), METAL, bevel=0.0001, segments=1, name="contact%d" % k)

    # The antenna, pushed down: a collar flush with the top and the whip's knob, top right (the user's right is +X).
    ax, ay = 0.0215, 0.0015
    collar = (0.0050, 0.0030, (ax, ay, H + 0.0010))
    lv(kit.cylinder(collar[0], collar[1], collar[2], BODY, verts=28, bevel=0.0008, segments=2, name="collar"), "0")
    lv(kit.cylinder(collar[0], collar[1], collar[2], BODY, verts=12, bevel=0.0005, segments=1, name="collar_lod1"), "1")
    knob = [(0.0030, 0.0), (0.0030, 0.0040), (0.0031, 0.0046), (0.0029, 0.0056), (0.0024, 0.0064), (0.0016, 0.0069),
            (0.0, 0.0071)]
    z0 = H + 0.0025
    lv(kit.lathe(knob, (ax, ay, z0), RUBBER, verts=20, name="knob", close_top=False), "0")
    lv(kit.lathe(knob[::2] + [knob[-1]], (ax, ay, z0), RUBBER, verts=8, name="knob_lod1", close_top=False), "1")
    lv(kit.cylinder(0.0034, 0.0090, (ax, ay, H + 0.0045), RUBBER, verts=6, bevel=0.0, name="antenna_lod2"), "2")

    kit.anchor("base", (0.0, 0.0, 0.0))
    kit.no_collider()
    kit.tag("phone_handset")
    kit.meta["lodDistances"] = [1.2, 3.5, 14.0]
    kit.meta["budget"] = [6500, 1200, 300]
