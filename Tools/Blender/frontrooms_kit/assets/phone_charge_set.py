"""Kit_PhoneChargeSet: the charging set as the player finds it (player_phone.md section 6, A75; the game-visual line's).

The pick-up: the empty cradle (Kit_PhoneCradle), the wall transformer lying on its side beside it (blades to the back),
and the lead between them coiled in two and a half loose loops on the surface. The level line places it (A75): on the
desk or the counter's high top of a floor station below LEVEL 0 (FrontRoomsMapWorld.Phone.cs, PhoneSetKit); taking it
(USE: TAKE CHARGER) gives the phone its charger.

ORIGIN: the surface under the set's centre, front to -Y. Tag desk_top. No collider (the map aims its own proxy for USE).

LODs: the player takes it standing at the desk, 1.2-1.9 m from its centre, so LOD0 holds to 3 m (times the quality's
lodBias: 1 on phones, tablets and in the Editor, 2 on desktop Ultra) and LOD1 keeps the coil round (every control point,
12 a loop; at every third point its loops were squares, seen in game at 1.9 m on 2026-12-04).
"""

import math

import _phone_common as pc
import _station_common as sc
import phone_cradle
import phone_transformer

NAME = "Kit_PhoneChargeSet"
LODS = None
SMOOTH_ANGLE = 40.0

CRADLE_ROT, CRADLE_AT = (0.0, 0.0, -10.0), (-0.080, 0.005, 0.0)
XF_ROT, XF_AT = (0.0, 90.0, 0.0), (0.095, -0.004, 0.029)


def _xf(p, rot, at):
    """The point p moved like pc.move(parts, rot, at) (rotations used here: one axis each)."""
    x, y, z = p
    ry, rz = math.radians(rot[1]), math.radians(rot[2])
    x, z = x * math.cos(ry) + z * math.sin(ry), -x * math.sin(ry) + z * math.cos(ry)
    x, y = x * math.cos(rz) - y * math.sin(rz), x * math.sin(rz) + y * math.cos(rz)
    return (x + at[0], y + at[1], z + at[2])


def build(kit):
    pc.register()
    n0 = len(kit.parts)
    cradle = phone_cradle.build_parts(kit)
    pc.move(pc.new_parts(kit, n0), CRADLE_ROT, CRADLE_AT)
    n1 = len(kit.parts)
    xf = phone_transformer.build_parts(kit)
    pc.move(pc.new_parts(kit, n1), XF_ROT, XF_AT)

    # The lead: out of the relief, down to the surface, two and a half loops, into the cradle's grommet.
    start = _xf(xf["cord_out"], XF_ROT, XF_AT)
    end = _xf(cradle["cord_in"], CRADLE_ROT, CRADLE_AT)
    r_cord = 0.0018
    pts = [start, (start[0] - 0.006, start[1] + 0.002, 0.016), (start[0] - 0.012, start[1] + 0.008, r_cord)]
    cx, cy = 0.010, 0.032
    radii = (0.027, 0.030, 0.028)
    a0 = math.radians(-70.0)
    steps = 30
    for i in range(steps + 1):
        f = i / steps * 2.5
        a = a0 + f * 2 * math.pi
        r = radii[min(int(f), 2)] + 0.0015 * math.sin(3.0 * a)
        pts.append((cx + r * math.cos(a), cy + r * math.sin(a), r_cord + 0.0034 * min(f, 2.0) / 2.0))
    behind = _xf((0.0, 0.085, 0.004), CRADLE_ROT, CRADLE_AT)
    pts += [(-0.030, 0.085, r_cord), behind]
    pts.append(end)
    pc.lv(kit.tube(sc.smooth_path(pts, 3), r_cord, "Prop_PlasticBlack", verts=8, name="lead"), "0")
    pc.lv(kit.tube(pts, r_cord, "Prop_PlasticBlack", verts=4, name="lead_lod1"), "1")

    kit.anchor("base", (0.0, 0.0, 0.0))
    kit.no_collider()
    kit.tag("phone_charge_set", "desk_top")
    kit.meta["lodDistances"] = [3.0, 8.0, 30.0]
    kit.meta["budget"] = [5000, 1400, 300]
