"""Kit_Lock_CylinderRound (RG7-DOORS, options A and C... A only on the sheet): the reception door's key cylinder, a
conventional 1-1/8 in mortise cylinder with a round satin-chrome (626) collar, set above the lever on the reception
face (D2_period.md 2.5 and 3.6; the lock agreed with the TWO-KEYS run through journal lines 'RG7-DOORS LOCK ...').

It keeps TODAY'S KEYWAY: the plug is main's Kit_Lock_Plug (brass 11.5 mm, 6 pins at 3.8 mm, the keyway in its sidecar,
cuts up), so any key of Kit_Key_Zone's blade family fits, shoulder stop at the plug face. Only the housing is new: the
IC shell's figure-8 core face becomes a plain round cylinder face with the plug low in it (the pin stacks above), as a
conventional pin-tumbler cylinder.

Origin (PART frame, 10_spec 1.2): THE KEYHOLE = the plug-face centre on its axis (Kit_Lock_Plug's origin). Front = Unity
+Z (kit -Y), outward. The cylinder's own centre is 4.0 mm above the keyhole. Placement: on the leaf's cylinder_p anchor
(the reception face; Y 1.000, Z 0.920) pushed out along the face normal by COLLAR_DEPTH (the collar's back on the leaf).
Anchors: keyhole (0, 0, 0); keyhole_in (0, 0, -0.10); keyhole_up (0, 0.10, 0); collar_back (0, 0, -COLLAR_DEPTH).
Motion: static. Slots: Prop_Chrome (housing, first), Prop_PlasticBlack (bore and face groove shadows).
LOD0 96-segment collar; LOD1 / LOD2 by limited dissolve (interact_lod_dissolve, as the IC shell).
"""

import math

import interact_lock_common as lc

NAME = "Kit_Lock_CylinderRound"
LOD1_RATIO = 0.385
LOD1 = LOD1_RATIO
LOD2_RATIO = 0.058
LOD_DISTANCES = (1.5, 4.0, 12.0)
BUDGET = 2200

CENTRE_Y = 0.0040                 # the cylinder's centre above the keyhole (the plug sits low)
COLLAR_R = 0.0180                 # 1-7/16 in collar ring
COLLAR_DEPTH = 0.0070             # collar back -> plug face
FACE_R = 0.0143                   # 1-1/8 in cylinder face
GROOVE_R0, GROOVE_R1 = FACE_R - 0.0004, FACE_R + 0.0001
BORE_R = 0.0118 / 2


def _housing(kit):
    m = lc.Mesh()
    rr = 0.0010
    c45 = math.radians(45)
    back = -COLLAR_DEPTH
    prof = [(0.0, back), (COLLAR_R, back), (COLLAR_R, -0.0032),
            (COLLAR_R - rr + rr * math.cos(c45), -0.0032 + rr * math.sin(c45)),
            (COLLAR_R - rr, -0.0022),                     # 1 mm round onto the domed front
            (0.0165, -0.0016),                            # the collar's domed front
            (FACE_R + 0.0003, -0.0009),
            (FACE_R + 0.0001, -0.0004),                   # the collar's lip round the cylinder face
            (FACE_R, -0.0004),
            (FACE_R - 0.0004, 0.0),                       # 0.4 mm chamfer: the face edge reads crisp
            (0.0, 0.0)]
    m.lathe(prof, 96, centre=(0.0, CENTRE_Y))
    return m.to_object(kit, "cylinder housing", lc.CHROME)


def _groove_cut():
    m = lc.Mesh()
    m.lathe([(GROOVE_R0, -0.0004), (GROOVE_R1, -0.0004), (GROOVE_R1, 0.001), (GROOVE_R0, 0.001)], 96, centre=(0.0, CENTRE_Y), closed=True)
    return m


def _bore_cut(z0, z1, segs=64):
    m = lc.Mesh()
    m.lathe([(0.0, z0), (BORE_R, z0), (BORE_R, z1), (0.0, z1)], segs)
    return m


def _wear(p, n, slot):
    x, y, z = p
    rad = math.hypot(x, y - CENTRE_Y)
    g = 1.0
    if rad > 0.0165 and abs(n[2]) < 0.95:
        g = 0.78                                   # the collar's rounded rim
    elif FACE_R - 0.0006 < rad < FACE_R + 0.0004 and z > -0.0006:
        g = 0.85                                   # the face edge
    if math.hypot(x, y) < BORE_R + 0.0015 and z > -0.0003:
        g = min(g, 0.82)                           # keys rub round the plug
    r = 0.92 if rad < FACE_R else 1.0
    return (r, g, 1.0)


def build(kit):
    lc.assert_keyway()
    housing = _housing(kit)
    lc.boolean(kit, housing, _bore_cut(-COLLAR_DEPTH - 0.001, 0.001, 64), slot=lc.DARK)
    lc.finish_part(housing, _wear, delete_below=-COLLAR_DEPTH + 0.0001)   # the back sits on the leaf
    kit.anchor("keyhole", lc.U(0.0, 0.0, 0.0))
    kit.anchor("keyhole_in", lc.U(0.0, 0.0, -0.10))
    kit.anchor("keyhole_up", lc.U(0.0, 0.10, 0.0))
    kit.anchor("collar_back", lc.U(0.0, 0.0, -COLLAR_DEPTH))
    lc.common_meta(kit, {"type": "static"}, LOD_DISTANCES, LOD1_RATIO, LOD2_RATIO, (BUDGET, 900, 150))
    kit.meta["collarDepth"] = COLLAR_DEPTH
    kit.meta["cylinderCentreAboveKeyhole"] = CENTRE_Y
    kit.meta["plug"] = "Kit_Lock_Plug (main): the same keyway, 6 pins; the door key = Kit_Key_Zone's blade family, shoulder stop"
    kit.tag("cylinder", "lock_static", "mortise_cylinder", "reception")
    assert BORE_R > 0.0115 / 2 + 0.0001                  # the plug turns freely
    assert CENTRE_Y + BORE_R < FACE_R - 0.0040            # the plug sits inside the face with room for the pin stacks above it
    lc.check(kit, BUDGET, (-COLLAR_R, CENTRE_Y - COLLAR_R, -COLLAR_DEPTH), (COLLAR_R, CENTRE_Y + COLLAR_R, 0.0), tol=0.0003)


import interact_lod_dissolve as _ld  # noqa: E402

_build_lod0 = build


def build(kit):  # noqa: F811
    _build_lod0(kit)
    _ld.use(kit, LOD1_RATIO, LOD2_RATIO)
