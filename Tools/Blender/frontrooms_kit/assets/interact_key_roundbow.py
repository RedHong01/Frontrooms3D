"""Option C (C-S, silhouette first): the reception's door key, an interchangeable-core OPERATING key with a round bow
opened into an "O" (R2 S30: the round bow marks operating keys; the 11 mm hole is this option's push for the outline).

Kit_Key_Zone's key frame, blade, section, keyway and shoulder stop (so it fits RG7-DOORS' Kit_Lock_Plug unchanged, their
LOCK proposal of 15:41): origin = the shoulder on the turning axis, +Z insertion, +Y cuts up, X = flat normal.
- Bow: a full circle D 27.0 mm, centre (z -19.5, y +0.5), a concentric hole D 11.0 (the rim is 8.0 mm all round), 2.2 mm
  thick with 0.5 mm rounded edges; the neck is Kit_Key_Zone's (y -4.5 .. +8.5, the stop that seats on the core face) with
  1 mm flares into the circle.
- Blade: Kit_Key_Zone's own, cut 3-1-4-2-5-3 (the stair key keeps 2-4-1-5-3-2).
- Overall 58.0 x 27.0 x 2.2 mm (z -33.0 .. +25.0, y -13.0 .. +14.0).
- Slot Prop_Brass (the spawn swaps it to Prop_BrassSatin, as for Kit_Key_Zone).
- ring_hole: the hole's back edge (0, 0.0005, -0.0250); ring_hole_centre (0, 0.0005, -0.0195).
LOD 1 / 3 / 12 m; LOD2 keeps the hole (limited dissolve keeps the inner loop).
"""

import math

import interact_key as ik
import interact_key_common as kc
import interact_key_twokeys_common as tk
from interact_key_common import U

NAME = "Kit_Key_RoundBow"
LOD1_RATIO, LOD2_RATIO = 900 / 2400, 180 / 2400
LOD1 = LOD1_RATIO
LOD_DISTANCES = (1.0, 3.0, 12.0)
BUDGET = (2400, 900, 180)
BITTING = (3, 1, 4, 2, 5, 3)

BOW_T = 0.0022
C = (-0.0195, 0.0005)     # (Z, Y)
R = 0.0135
HOLE_R = 0.0055
NECK_Y = (-0.0045, 0.0085)


def build(kit):
    tk.register_slots()
    kc.assert_blade_spec()
    outline, _ = tk.bow_neck_outline(C[0], C[1], R, NECK_Y[0], NECK_Y[1], 0.001, seg_circle=96, seg_fillet=5)
    hole = kc.circle(C[0], C[1], HOLE_R, 64)
    to3 = lambda u, v, w: U(w, v, u)
    bow = kc.slab(kit, outline, BOW_T, "Prop_Brass", to3, round_r=0.0005, round_segs=3,
                  holes=[{"poly": hole, "chamfer": 0.0004}], name="bow")
    with tk.with_bitting(BITTING):
        blade = ik.build_blade(kit)

    def grime(p):
        z = -p.y
        return (0.80 if z < -0.006 else 1.0, 1.0, 1.0, 1.0)
    kc.paint_wear(bow, grime)
    kc.paint_wear(blade)

    kit.anchor("shoulder", U(0, 0, 0))
    kit.anchor("tip", U(0, 0, 0.025))
    kit.anchor("insert_dir", U(0, 0, 0.10))
    kit.anchor("cuts_up", U(0, 0.10, 0))
    kit.anchor("grip", U(0, 0.0005, -0.018))
    kit.anchor("ring_hole", U(0, 0.0005, -0.0250))
    kit.anchor("ring_hole_centre", U(0, 0.0005, -0.0195))
    kit.anchor("ring_hole_dir", U(0.10, 0.0005, -0.0250))
    kit.no_collider()
    kit.tag("interactable", "key")
    kc.lod_meta(kit, LOD_DISTANCES, BUDGET)
    kit.meta["keyFrame"] = {"origin": "shoulder on the turning axis", "insert": "+Z", "cutsUp": "+Y", "flatNormal": "X"}
    kit.meta["bitting"] = {"cutZ": list(kc.CUT_Z), "steps": list(BITTING), "step": kc.CUT_STEP, "base": kc.CUT_BASE,
                           "flat": kc.CUT_FLAT, "flankDegFromVertical": kc.CUT_FLANK_DEG, "tipBevelZ": kc.TIP_BEVEL_Z, "tipY": kc.TIP_Y}
    kit.meta["bow"] = {"shape": "O", "diameter": 0.027, "hole": 0.011, "centreZY": [C[0], C[1]], "thickness": BOW_T}
    kit.meta["twoKeys"] = "option C (C-S): the door key's blank; build stage K/build, not in main"
    lo, hi = kc.eval_bounds_unity(kit)
    assert abs(hi[2] - 0.025) < 3e-5 and abs(lo[2] + 0.033) < 3e-5, ("length", lo, hi)
    assert abs(lo[1] + 0.013) < 3e-5 and abs(hi[1] - 0.014) < 3e-5, ("bow", lo, hi)
    kit.meta["trianglesCheck"] = kc.check_budget(kit, BUDGET[0], tol=0.6)


import interact_lod_dissolve as _ld  # noqa: E402

_build_lod0 = build


def build(kit):  # noqa: F811
    _build_lod0(kit)
    _ld.use(kit, LOD1_RATIO, LOD2_RATIO)
