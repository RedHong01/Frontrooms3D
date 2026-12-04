"""Kit_CeilingSensor: the building's room sensor that tells the phone which room it is in (player_phone.md section 1).

The fiction (the narrative line's to write): a 1989-92 infrared location system of the Active Badge kind, one sensor
per room, telling a carried device its room and nothing else. The look keeps clear of everything that could read as a
threat or as the Relay: putty plastic and a RECTANGULAR body (the ALARM ZONE tell's detector, Kit_AlarmDetector, is a
round ivory head on a red base; red is the alarm family), a dark smoked strip window rather than a camera-like dome,
and one small STEADY green lamp that never blinks or changes (rule 11: nothing here senses, shows or varies with the
Relay or the player).

ORIGIN: the sensor's centre on the CEILING plane; it hangs into -Z (Unity -Y). Tag "ceiling" -> placement Ceiling.
No collider. LODs: LOD0 at 1-3 m, LOD1 from 3 m, LOD2 from 8 m.
"""

import _phone_common as pc

NAME = "Kit_CeilingSensor"
LODS = None
SMOOTH_ANGLE = 40.0

BODY = "Prop_PlasticPutty"
WINDOW = "Prop_GlassCRT"
L, Wd, Dp = 0.110, 0.062, 0.024


def build(kit):
    pc.register()
    lv = pc.lv
    lv(kit.box((L + 0.010, Wd + 0.010, 0.003), (0, 0, -0.0015), BODY, bevel=0.0010, segments=1, name="plate"), "01")
    lv(kit.box((L, Wd, Dp), (0, 0, -0.003 - Dp / 2), BODY, bevel=0.0050, segments=3, name="body"), "0")
    lv(kit.box((L, Wd, Dp), (0, 0, -0.003 - Dp / 2), BODY, bevel=0.0040, segments=1, name="body_lod12"), "12")
    bottom = -0.003 - Dp
    # The window: a smoked half-round strip along the body, set into the bottom face.
    lv(kit.cylinder(0.0085, 0.050, (-0.012, 0, bottom + 0.0010), WINDOW, verts=24, rot=(0, 90, 0), bevel=0.0010,
                    segments=2, name="window"), "0")
    lv(kit.cylinder(0.0085, 0.050, (-0.012, 0, bottom + 0.0010), WINDOW, verts=8, rot=(0, 90, 0), bevel=0.0,
                    name="window_lod12"), "12")
    # The steady lamp and its bezel; vent slots at the other end.
    lv(kit.cylinder(0.0030, 0.0012, (0.036, 0, bottom - 0.0002), BODY, verts=16, bevel=0.0003, segments=1,
                    name="lamp_bezel"), "0")
    lv(kit.cylinder(0.0016, 0.0016, (0.036, 0, bottom - 0.0006), "Prop_LEDGreen", verts=12, bevel=0.0005, segments=2,
                    name="lamp"), "01")
    for k in range(4):
        kit.box((0.0012, 0.030, 0.0006), (0.020 + k * 0.0040, 0, bottom + 0.0001), "Prop_Rubber", bevel=0.0002,
                segments=1, name="vent")

    kit.anchor("base", (0.0, 0.0, 0.0))
    kit.no_collider()
    kit.tag("ceiling", "phone_sensor")
    kit.meta["lodDistances"] = [3.0, 8.0, 25.0]
    kit.meta["budget"] = [1200, 300, 60]
