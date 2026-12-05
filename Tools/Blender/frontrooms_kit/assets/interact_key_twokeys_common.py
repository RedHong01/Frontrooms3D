"""TWO-KEYS build stage (game visual, 2026-11-22): shared helpers for the option kits.

NOT AN ASSET (no NAME). Built through main's own pipeline (Tools/Blender/frontrooms_kit: kitlib, kitlod, build_asset,
interact_key_common, interact_lod_dissolve), read only; every output goes to K/build/out (never to main).

- with_bitting(steps): a blade cut to another bitting on Kit_Key_Zone's own blade (section, keyway, cut stations, step,
  flanks, tip): interact_key_common reads CUT_STEPS at call time, so the module global is swapped for the build and put
  back after (the spec check runs first on the shipped bitting).
- bow_neck_outline(): a round bow (circle) joined to the key's neck (z -> 0 at the shoulder stop) with fillets, CCW in
  (Z, Y) of the key frame, the same construction as interact_key.bow_outline.
- lathe(): a revolved profile (domes, snap caps, rivet heads) around a Unity axis.
"""

import contextlib
import math

import bmesh
import bpy
from mathutils import Matrix, Vector

import interact_key as ik
import interact_key_common as kc
import kitlib
from interact_key_common import U


def register_slots():
    kc.register_slots()
    # preview colours only; the Unity look comes from Resources/Surfaces (staged surfaces for the batch)
    kitlib.register_slot("Prop_BrassWorn", (0.56, 0.42, 0.22), 0.62, 1.0)       # #8F6B38-ish tarnished field
    kitlib.register_slot("Prop_NickelSatin", (0.77, 0.75, 0.70), 0.58, 1.0)     # #C4BEB2
    kitlib.register_slot("Prop_LeatherBlack", (0.118, 0.106, 0.098), 0.62, 0.0)  # #1E1B19
    kitlib.register_slot("Prop_ChromeSatin", (0.80, 0.80, 0.80), 0.5, 1.0)


@contextlib.contextmanager
def with_bitting(steps):
    old = kc.CUT_STEPS
    kc.CUT_STEPS = tuple(steps)
    try:
        assert min(kc.cut_bottoms()) > 0.0018, "a cut reaches the groove"
        yield
    finally:
        kc.CUT_STEPS = old


def bow_neck_outline(cz, cy, R, ny0, ny1, rf, seg_circle=96, seg_fillet=6):
    """Circle (cz, cy, R) + neck from the circle's front to z = 0 between y = ny0 and y = ny1, radius-rf flares."""
    f1 = ik._fillet_centre(ny1, +1, (cz, cy), R, rf)
    f2 = ik._fillet_centre(ny0, -1, (cz, cy), R, rf)
    t1 = math.degrees(math.atan2(f1[1] - cy, f1[0] - cz))
    t2 = math.degrees(math.atan2(f2[1] - cy, f2[0] - cz))
    pts = [(0.0, ny0), (0.0, ny1)]
    a_end = math.degrees(math.atan2(cy - f1[1], cz - f1[0]))
    if a_end > -90:
        a_end -= 360
    pts += kc.arc(f1[0], f1[1], rf, -90.0, a_end, seg_fillet)
    span = (360.0 + t2) - t1
    pts += kc.arc(cz, cy, R, t1, 360.0 + t2, max(12, int(round(seg_circle * span / 360.0))))
    a_start = math.degrees(math.atan2(cy - f2[1], cz - f2[0]))
    pts += kc.arc(f2[0], f2[1], rf, a_start, 90.0, seg_fillet)
    return kc.dedupe(pts), (t1, t2)


def lathe(kit, profile, slot, centre_U, axis_U=(0.0, 1.0, 0.0), segs=24, name="lathe", cap_top=True):
    """Revolve profile [(r, h), ...] (h along the axis, r >= 0) about axis_U through centre_U (Unity metres).
    A first or last point with r == 0 closes that end on the axis."""
    bm = bmesh.new()
    rings = []
    for r, h in profile:
        if r <= 1e-7:
            rings.append([bm.verts.new((0.0, 0.0, h))])
        else:
            rings.append([bm.verts.new((r * math.cos(2 * math.pi * i / segs), r * math.sin(2 * math.pi * i / segs), h)) for i in range(segs)])
    for a, b in zip(rings, rings[1:]):
        if len(a) == 1 and len(b) == 1:
            continue
        if len(a) == 1:
            for i in range(segs):
                bm.faces.new((a[0], b[i], b[(i + 1) % segs]))
        elif len(b) == 1:
            for i in range(segs):
                bm.faces.new((a[i], a[(i + 1) % segs], b[0]))
        else:
            for i in range(segs):
                j = (i + 1) % segs
                bm.faces.new((a[i], a[j], b[j], b[i]))
    if len(rings[0]) > 1:
        bm.faces.new(list(reversed(rings[0])))
    if cap_top and len(rings[-1]) > 1:
        bm.faces.new(rings[-1])
    obj = kc.new_obj(kit, bm, slot, name)
    kc.orient(obj, centre_U, axis_U, (0.0, 0.0, 1.0) if abs(axis_U[2]) < 0.9 else (1.0, 0.0, 0.0))
    return obj


def bent_strap(kit, slot, width, thick, centre_v, centre_y, radius, a0, a1, segs=10, name="fold"):
    """A strap of width (Unity X) and thickness bent round an axis along X at (v = Unity Z, y): inner radius
    `radius`, from angle a0 to a1 (degrees, 0 = +Z, 90 = +Y), as a closed solid (lying keeper's folds)."""
    bm = bmesh.new()
    hw = width / 2
    rings = []
    for k in range(segs + 1):
        a = math.radians(a0 + (a1 - a0) * k / segs)
        ri, ro = radius, radius + thick
        ci, si = math.cos(a), math.sin(a)
        pts = [(-hw, centre_y + ri * si, centre_v + ri * ci), (hw, centre_y + ri * si, centre_v + ri * ci),
               (hw, centre_y + ro * si, centre_v + ro * ci), (-hw, centre_y + ro * si, centre_v + ro * ci)]
        rings.append([bm.verts.new(U(*p)) for p in pts])
    for a, b in zip(rings, rings[1:]):
        for i in range(4):
            j = (i + 1) % 4
            bm.faces.new((a[i], a[j], b[j], b[i]))
    bm.faces.new(rings[0])
    bm.faces.new(list(reversed(rings[-1])))
    return kc.new_obj(kit, bm, slot, name)


def tube_path(kit, pts_U, radius, slot, verts=10, name="wire", cap_start=True, cap_end=True):
    """Round wire along Unity points (kc.sweep in Blender space)."""
    return kc.sweep(kit, [U(*p) for p in pts_U], [radius] * len(pts_U), slot, verts=verts, name=name,
                    cap_start=cap_start, cap_end=cap_end)
