"""The break kits of the RG7 A8 reception doors (3D建模, 2026-12-05; research/double_doors/20_design.md Part R, the A8 pick;
the method of door_break_map_bases.py and interact_door_frame_da_break.py, research/door_break/52_production.md). RG7 landed the
8'0" reception leaves and their tall frame with no break family, so a Relay break of E1 / E2 showed the plain throw and
bounce of the intact leaf. These are the three kits that give those doors the steel family's break:

  Kit_DoorLeafBreak_ReceptionTall_DA   THE FAMILY (hangs on the A8 rows' leaf, Kit_DoorLeaf_ReceptionTall_DA): the INTACT
                                       8'0" leaf (rc_door_leaf_tall: main's build_steel under rc_door_tall.tall()) minus the
                                       steel window Z 0.60-0.995 x Y 0.50-1.22, every LOD, so the A8 lite (cut-out, steel kit
                                       frame, six screws, Glass_WiredBalanced), the 10 in top rail, the kick plates and the
                                       pivot plates stay through every stage on the same vertices, UVs and wear. The lite's
                                       frame starts at Y 1.2889, 69 mm above the window's top, and ends at Z 0.5952, so no
                                       plane touches it and the steel family's cassettes, debris and throws (M0-M2, Deb0-2,
                                       throw0-3: the lock end at the hardware heights A8 keeps, latch 0.9365, armor front
                                       0.968, cylinder 1.000) close the window as they do on the SteelLite base (its lite
                                       clears the window by 9 mm). The face slot Prop_SteelBrown is renamed Door_Enamel, so
                                       the break's slot swap gives the body, the cassettes and the debris the intact leaf's
                                       own dark bronze (FrontRoomsDoorBreakVisual: IsMapMemberFace takes Prop_SteelBrown) and
                                       the palette named after it colours the grit and the chips.
  Kit_DoorLeafBreak_ReceptionTallP_DA  the other hand's base (rc_door_leaf_tall_p: the lite's six screws on face P), the same
                                       cut. Not a family entry: the family's sidecar names it (handP) and the break spawns it
                                       when (dressed P hand) XOR (BurstSign < 0); the break root is mirrored by BurstSign, so
                                       the screws stay on the face the intact leaf showed them, whatever the burst side.
  Kit_DoorFrameBreak_SteelTall_DA      the strike-zone family of the tall frame (hangs on Kit_DoorFrame_SteelTall_DA):
                                       interact_door_frame_da_break's steel recipe on rc_door_frame_tall (main's steel DA
                                       frame at the 2.438 m lining): the zone Y 0.70-1.30 x Z > 0.985 cut out of the intact
                                       frame, shipped INTACT / D2 / TORN (soffit dent, face-band flare, the brush fin bent 35
                                       then 70 deg); the strike stays at 0.968 m, so the zone and the stages are the 2.1 m
                                       frame's.

Every sidecar copies the landed steel family's data from main (Kit_DoorLeafBreak_Steel_DA.json: motifs, throws, window,
burst, palettes, colliders, lodDistances) and adds: the hand, the tall door's anchors (head dust under the 2.438 m lining,
the top pivot at the 2.435 m leaf top), the Prop_SteelBrown face palette, bounds and per-LOD triangles.

Run one Blender process per kit (rc_door_tall.tall() patches main's DA module globals for one build; a process of its own
keeps every other kit untouched), headless, after the intact kits:
  /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup \
      --python Tools/Blender/frontrooms_kit/assets/door_break_reception_bases.py -- --kit <name> [--out-root <unity project>] \
      [--src-root <unity project>]
--kit is one of the three names above; --src-root names the project whose landed Kit_DoorLeafBreak_Steel_DA.json the leaf
bases copy (default: --out-root).
"""

import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))

import kitlib  # noqa: E402,F401
import interact_door_break_kitcut as kc  # noqa: E402

FAMILY = "Kit_DoorLeafBreak_ReceptionTall_DA"
HAND_P = "Kit_DoorLeafBreak_ReceptionTallP_DA"
FRAME_FAMILY = "Kit_DoorFrameBreak_SteelTall_DA"
ROW_LEAF = "Kit_DoorLeaf_ReceptionTall_DA"           # the leaf of the A8 rows RC-F8 / RC-K8 (LeafKitOf reads it on both hands)
ROW_FRAME = "Kit_DoorFrame_SteelTall_DA"
STEEL_BASE = "Kit_DoorLeafBreak_Steel_DA"
FACE = "Prop_SteelBrown"

WIN_Z0 = 0.600                                     # the steel family's window (Kit_DoorLeafBreak_Steel_DA.json "window")
WIN_Z1 = 0.995
WIN_Y = (0.50, 1.22)
LITE_GAP_MIN = 0.050                               # the lite's frame must stand this far above the window (A8: 0.0689)
KEEP = ("material", "burst", "window", "motifs", "throws", "palettes", "lodDistances", "frontAxis", "noCollider", "colliders")

# The Prop_SteelBrown face palette (FrontRoomsDoorBreakVisual.PaletteArray: a palette named after the intact face's material
# takes the face slot). By the landed method (Tools/door_break/make_dust_textures.py palette_from): 8192 texels of the
# material's _BaseMap (Resources/Surfaces/Textures/Prop_SteelBrown_A.png, mean sRGB 58.5 / 45.5 / 36.5 = #3B2E25) taken to
# linear and multiplied by the material's _BaseColor in linear (stored white: 1, 1, 1), sorted by luminance into 8 bins,
# numpy default_rng(1205); the 7 darkest bins (as the enamel's 'steel' palette keeps 7) + the grey shop primer (Part A's
# leaf-wear chip, the map members' primer, linear 0.150, 0.150, 0.145). The bins match the landed 'steelframe' palette (the
# same texture) within 0.0002. Tool: W/modeling/door_break_a8/tools/steelbrown_palette.py.
PALETTE_STEELBROWN = [0.03227, 0.02081, 0.01403, 0.03742, 0.0239, 0.01592, 0.03973, 0.02535, 0.01704, 0.0422, 0.02698, 0.01812,
                      0.0445, 0.02761, 0.01874, 0.04687, 0.02898, 0.01969, 0.0496, 0.03048, 0.02067, 0.15, 0.15, 0.145]

FRAME_SPEC = dict(name=FRAME_FAMILY, module="rc_door_frame_tall", material="steel", hangsOn=[ROW_FRAME], stages=[("D2", 3), ("TORN", 4)],
                  slotSwaps=[{"kit": "*", "from": "Prop_Chrome", "to": "Prop_ChromeSatin"}])


def dedupe(seq):
    out = []
    for s in seq:
        if s not in out:
            out.append(s)
    return out


def reaches_window(f):
    """Only faces that reach into the lock end (Z > 0.60) are cut: the planes never touch the hinge half or the lite."""
    return any(kc.to_unity(v.co)[2] > WIN_Z0 + 1e-6 for v in f.verts)


def window_inside(c, _f):
    return c[2] > WIN_Z0 and WIN_Y[0] < c[1] < WIN_Y[1]


def leaf_body(module):
    """{level: Piece} of the intact leaf minus the window, the intact triangles per level, and the intact kit's meta."""
    intact, kit = kc.build_intact(module)
    meta = dict(kit.meta)
    la = meta.get("liteAsserts") or {}
    fy, fz = la.get("frameY"), la.get("frameZ")
    assert fy and fz, "%s: no liteAsserts (frameY / frameZ)" % module.NAME
    assert fy[0] - WIN_Y[1] >= LITE_GAP_MIN, "%s: the lite frame (Y %.4f) is within %.3f m of the window's top" % (module.NAME, fy[0], LITE_GAP_MIN)
    assert fz[1] < WIN_Z0, "%s: the lite frame reaches Z %.4f, into the window" % (module.NAME, fz[1])
    tris = {lv: pc.tris() for lv, pc in intact.items()}
    bodies = {}
    for lv, pc in intact.items():
        for y in WIN_Y:
            kc.cut(pc, "Y", y, [f for f in pc.bm.faces if reaches_window(f)])
        kc.cut(pc, "Z", WIN_Z0, [f for f in pc.bm.faces if reaches_window(f)])
        body, win = kc.split(pc, window_inside)
        assert len(win.bm.faces) > 0, "%s L%d: nothing inside the window" % (module.NAME, lv)
        assert FACE in body.slots, "%s L%d: no %s slot in the body" % (module.NAME, lv, FACE)
        body.slots = ["Door_Enamel" if s == FACE else s for s in body.slots]
        bodies[lv] = body
    return bodies, tris, meta


def bounds(objs):
    pts = [kc.to_unity(o.matrix_world @ v.co) for o in objs for v in o.data.vertices]
    lo = [round(min(p[i] for p in pts), 5) for i in range(3)]
    hi = [round(max(p[i] for p in pts), 5) for i in range(3)]
    return lo, hi


def scene_parts():
    import bpy
    return [o for o in bpy.data.objects if o.type == "MESH"]


def tall_anchors(anchors):
    """The steel family's anchors on the 8'0" door: the head dust under the 2.438 m lining, the top pivot at the 2.435 m
    leaf top (the 2.1 m door's 2.098 / 2.095 + the tall door's rise); the lock-end anchors stay (the hardware heights do)."""
    import interact_door_common as dc
    import rc_door_tall as rt
    out = json.loads(json.dumps(anchors))
    for a in out:
        p = a.get("pos")
        if a.get("name", "").startswith("head_dust"):
            assert abs(p[1] - dc.LINING_Y) < 1e-4, "head dust anchor %s at Y %.4f, not the 2.1 m lining" % (a["name"], p[1])
            p[1] = round(rt.TALL_LINING_Y, 4)
        elif a.get("name") == "pivot_top":
            assert abs(p[1] - dc.LEAF_Y1) < 1e-4, "pivot_top at Y %.4f, not the 2.1 m leaf top" % p[1]
            p[1] = round(rt.TALL_LEAF_Y1, 4)
    return out


def build_leaf(name, models, src_models):
    if name == FAMILY:
        import rc_door_leaf_tall as module
        hand = "S"
    else:
        import rc_door_leaf_tall_p as module
        hand = "P"
    with open(os.path.join(src_models, STEEL_BASE + ".json")) as f:
        side = json.load(f)
    assert side.get("window") == {"z": [WIN_Z0, WIN_Z1], "y": list(WIN_Y)}, "the steel family's window moved: %s" % side.get("window")
    bodies, intact_tris, kmeta = leaf_body(module)
    meta = {k: json.loads(json.dumps(side[k])) for k in KEEP if k in side}
    meta["anchors"] = tall_anchors(side.get("anchors", []))
    pals = [p for p in meta.get("palettes", []) if p.get("name") != FACE]
    assert len(PALETTE_STEELBROWN) == 24
    pals.append({"name": FACE, "linear": PALETTE_STEELBROWN})
    meta["palettes"] = pals
    meta.update(name=name, intact=module.NAME, hangsOn=[ROW_LEAF], liteBody=True, hand=hand,
                triangles=bodies[0].tris(), trianglesLod1=bodies[1].tris(), trianglesLod2=bodies[2].tris(),
                intactTris=[intact_tris.get(lv, 0) for lv in (0, 1, 2)])
    if hand == "S":
        meta["handP"] = HAND_P
    else:
        meta["handOf"] = FAMILY
    for k in ("doorHeight", "liteForm", "liteRect", "liteScrewFace"):
        if k in kmeta:
            meta[k] = kmeta[k]
    meta["note"] = ("base only (%s hand): the intact %s minus the steel window; its cassettes, debris and throws are %s's (the "
                    "A8 lite's frame stands 69 mm above the window); the face slot is Door_Enamel so the break gives it the "
                    "intact leaf's Prop_SteelBrown, and the Prop_SteelBrown palette colours its grit and chips. %s"
                    % (hand, module.NAME, STEEL_BASE,
                       "The family: hangs on the A8 rows' leaf; handP is the base the break spawns when (dressed P hand) XOR "
                       "(BurstSign < 0)." if hand == "S" else
                       "Not a family entry: the family (%s) names it in handP and the break spawns it by name." % FAMILY))
    tags = dedupe(["production_p3", "door_vision", "map_member", "reception", "tall_door"])
    tris = kc.export(models, name, {"body_L%d" % lv: p for lv, p in bodies.items()}, None, meta=meta, tags=tags)
    lo, hi = bounds(scene_parts())
    patch_sidecar(models, name, {"boundsMin": lo, "boundsMax": hi})
    print("[reception bases] %s (%s hand): body tris %s (intact %s), slots %s, bounds %s %s"
          % (name, hand, [tris.get("body_L%d" % lv) for lv in (0, 1, 2)], meta["intactTris"],
             sorted({s for b in bodies.values() for s in b.slots}), lo, hi))


def build_frame(models, src_models):
    import interact_door_frame_da_break as fdb
    tris_pre = fdb.build_family(dict(FRAME_SPEC), models)
    import rc_door_tall as rt
    lo, hi = bounds(scene_parts())
    side = json.load(open(os.path.join(models, FRAME_FAMILY + ".json")))
    kit = {}
    kit_json = os.path.join(src_models, ROW_FRAME + ".json")
    if os.path.exists(kit_json):
        with open(kit_json) as f:
            kit = json.load(f)
    patch_sidecar(models, FRAME_FAMILY, {
        "intact": ROW_FRAME,
        # build_family's intactTris count the intact frame AFTER the zone's plane cuts (as on Kit_DoorFrameBreak_Steel_DA);
        # the intact kit itself (the swap's "before"):
        "intactKitTris": [kit.get("triangles", 0), kit.get("trianglesLod1", 0), kit.get("trianglesLod2", 0)],
        "triangles": tris_pre.get("body_L0", 0), "trianglesLod1": tris_pre.get("body_L1", 0), "trianglesLod2": tris_pre.get("body_L2", 0),
        "boundsMin": lo, "boundsMax": hi,
        "tags": dedupe(side.get("tags", []) + ["reception", "tall_door"]),
        "doorHeight": {"opening": rt.TALL_LINING_Y, "note": "RG7 option A8: the tall frame's strike zone; the strike stays at 0.968 m"},
        "note": ("the strike zone of the 8'0\" frame (Kit_DoorFrame_SteelTall_DA): interact_door_frame_da_break's steel recipe on "
                 "rc_door_frame_tall (the zone, stages and slot swaps of Kit_DoorFrameBreak_Steel_DA); body = the intact tall frame "
                 "minus Y 0.70-1.30 x Z > 0.985"),
    })
    print("[reception bases] %s: bounds %s %s" % (FRAME_FAMILY, lo, hi))


def patch_sidecar(models, name, extra):
    path = os.path.join(models, name + ".json")
    with open(path) as f:
        side = json.load(f)
    side.update(extra)
    with open(path, "w", newline="\n") as f:
        json.dump(side, f, indent=1)


def main(argv):
    out_root = os.path.abspath(os.path.join(HERE, "..", "..", "..", ".."))
    src_root = None
    kit = None
    i = 0
    while i < len(argv):
        if argv[i] == "--out-root":
            out_root = argv[i + 1]; i += 2; continue
        if argv[i] == "--src-root":
            src_root = argv[i + 1]; i += 2; continue
        if argv[i] == "--kit":
            kit = argv[i + 1]; i += 2; continue
        i += 1
    assert kit in (FAMILY, HAND_P, FRAME_FAMILY), "--kit must be one of %s, %s, %s" % (FAMILY, HAND_P, FRAME_FAMILY)
    models = os.path.join(out_root, "Assets", "Resources", "Props", "Models")
    src_models = os.path.join(src_root or out_root, "Assets", "Resources", "Props", "Models")
    os.makedirs(models, exist_ok=True)
    if kit == FRAME_FAMILY:
        build_frame(models, src_models)
    else:
        build_leaf(kit, models, src_models)
    print("[reception bases] OK %s" % kit)


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
