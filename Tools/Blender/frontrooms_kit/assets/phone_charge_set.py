"""Kit_PhoneChargeSet: the charging set as the player finds it (player_phone.md section 6, A75; the game-visual line's).

The pick-up: the empty cradle (Kit_PhoneCradle), the wall transformer lying on its side beside it (blades to the back),
and the lead between them coiled in two and a half loose loops on the surface. The level line places it (A75): on the
desk or the counter's high top of a floor station below LEVEL 0 (FrontRoomsMapWorld.Phone.cs, PhoneSetKit); taking it
(USE: TAKE CHARGER) gives the phone its charger.

The card (Kit_PhoneChargeCard's build_parts; closeup_brief.md 2.1) lies where the last user left it: flat on the
surface, mostly under the cradle's foot, turned CARD_ROT off the set's axis, its face up and its title edge to the back
(the print reads from the front); its lower-left corner shows in front of the foot under the red lamp, its right end
between the foot and the transformer, where the lead comes down onto it and the coil lies on its far corner. So the
black set carries a white mark that reads as paper from the prompt range, and the card stays inside the set's footprint
(its front corner at Unity z 0.0562; the foot's corner reaches 0.0565), so no station spot moves. The cradle stands on
the card (lifted by the card's top, 0.35 mm: its foot would otherwise pass through the card) and the lead rests on it
(lifted by the same where it crosses, eased over the card's edge). The card is its own renderer, card_LOD0 (the slab),
card_LOD1 and card_LOD2 (the face alone), beside the set's levels in the FBX (one LODGroup: Unity puts every _LODn
child in level n), so FrontRoomsPhoneSetShot can hide it when it hands the hero card (Kit_PhoneChargeCard) to the eye.
The face stays in the far level: what shows of the card is a white patch about as wide as the transformer, and it must
not vanish at the far switch (Red 11-13: no level swapped in where the player can see it change). The anchors "card",
"card_dir" and "card_up" (the card's face centre, and + 0.1 m along its normal and toward its title edge) are where that
card spawns.

ORIGIN: the surface under the set's centre, front to -Y. Tag desk_top. No collider (the map aims its own proxy for USE).

LODs: the player takes it standing at the desk, 1.2-1.9 m from its centre, so LOD0 holds to 3 m (times the quality's
lodBias: 1 on phones, tablets and in the Editor, 2 on desktop Ultra) and LOD1 keeps the coil round (every control point,
12 a loop; at every third point its loops were squares, seen in game at 1.9 m on 2026-12-04).
"""

import json
import math

import _phone_common as pc
import _station_common as sc
import phone_card
import phone_cradle
import phone_transformer

NAME = "Kit_PhoneChargeSet"
LODS = None
SMOOTH_ANGLE = 40.0

CARD_ROT = 6.0                          # degrees about Z, counter-clockwise seen from above
CARD_AT = (-0.0528, -0.01167)           # the card's centre on the surface
CARD_HAIR = 0.00005                     # the card's back this far over the surface: on it, never in it
CARD_TOP = CARD_HAIR + phone_card.T     # the card's face: the cradle stands on it
CARD_LODS = (1, 2, 2)                   # phone_card levels drawn as the set's LOD0, LOD1, LOD2

CRADLE_ROT, CRADLE_AT = (0.0, 0.0, -10.0), (-0.080, 0.005, CARD_TOP)
XF_ROT, XF_AT = (0.0, 90.0, 0.0), (0.095, -0.004, 0.029)

PRINT_ART = ("STAND-IN card print, cradle plate and transformer label (TeX Gyre Heros and the WORLD_TYPE sans) until "
             "\u5e73\u9762\u89c6\u89c9 / \u4fe1\u606f\u8bbe\u8ba1 deliver: "
             "structures_assets/kits/player_phone/research/closeup/closeup_brief.md")


def _xf(p, rot, at):
    """The point p moved like pc.move(parts, rot, at) (rotations used here: one axis each)."""
    x, y, z = p
    ry, rz = math.radians(rot[1]), math.radians(rot[2])
    x, z = x * math.cos(ry) + z * math.sin(ry), -x * math.sin(ry) + z * math.cos(ry)
    x, y = x * math.cos(rz) - y * math.sin(rz), x * math.sin(rz) + y * math.cos(rz)
    return (x + at[0], y + at[1], z + at[2])


def _inside(x, y):
    """Signed distance in plan from the card's edge, positive inside."""
    a = math.radians(CARD_ROT)
    dx, dy = x - CARD_AT[0], y - CARD_AT[1]
    u, v = dx * math.cos(a) + dy * math.sin(a), -dx * math.sin(a) + dy * math.cos(a)
    return min(phone_card.L / 2 - abs(u), phone_card.W / 2 - abs(v))


def _step(e0, e1, x):
    t = min(1.0, max(0.0, (x - e0) / (e1 - e0)))
    return t * t * (3.0 - 2.0 * t)


def _on_card(points, r_cord):
    """The lead where it lies on the card: lifted by the card's top, eased across the card's edge within the cord's own
    radius (a cord bends over a 0.35 mm step), and only where it rests on the surface or on a loop under it."""
    out = []
    for x, y, z in points:
        rest = 1.0 - _step(r_cord + 0.0036, 0.010, z)
        out.append((x, y, z + CARD_TOP * _step(-r_cord, r_cord, _inside(x, y)) * rest))
    return out


def _card(kit):
    """The card as found, its own objects (card_LOD0-2), out of kit.parts: placed, transforms baked into the meshes
    (identity nodes, like the joined levels), shaded as kitlib shades its levels."""
    cards = []
    for lod, level in enumerate(CARD_LODS):
        obj = phone_card.build_parts(kit, level, adopt=False, name="card_LOD%d" % lod)
        obj.name = obj.data.name = "card_LOD%d" % lod
        pc.move([obj], (0.0, 0.0, CARD_ROT), (CARD_AT[0], CARD_AT[1], CARD_HAIR))
        obj.data.transform(obj.matrix_basis)
        obj.matrix_basis.identity()
        obj.data.shade_smooth()
        obj.data.set_sharp_from_angle(angle=math.radians(SMOOTH_ANGLE))
        obj.hide_render = lod > 0          # the library's preview shows LOD0 only
        cards.append(obj)
    return cards


def _export_with(kit, extra):
    """kitlib exports the joined levels only (Kit.export selects kit.object and _lod_objects()). For this kit's export
    the selection also takes the card's objects; then the sidecar lists their slots (FrontRoomsKitImporter remaps the
    materials by the sidecar's slot list) and counts their triangles in the level they draw in. (build_asset's console
    line prints kit.meta, the joined levels alone; the sidecar holds the totals.)"""
    export = kit.export
    lod_objects = kit._lod_objects

    def export_with(fbx_path, json_path, name=None):
        kit._lod_objects = lambda: lod_objects() + list(extra)
        try:
            export(fbx_path, json_path, name)
        finally:
            del kit._lod_objects
        with open(json_path) as f:
            meta = json.load(f)
        for lod, obj in enumerate(extra):
            for m in obj.data.materials:
                if m is not None and m.name not in meta["slots"]:
                    meta["slots"].append(m.name)
            tris = sum(len(p.vertices) - 2 for p in obj.data.polygons)
            key = "triangles" if lod == 0 else "trianglesLod%d" % lod
            meta[key] = meta.get(key, 0) + tris
        with open(json_path, "w") as f:
            json.dump(meta, f, indent=1)

    kit.export = export_with


def build(kit):
    pc.register()
    phone_card.register_slots()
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
    pc.lv(kit.tube(_on_card(sc.smooth_path(pts, 3), r_cord), r_cord, "Prop_PlasticBlack", verts=8, name="lead"), "0")
    pc.lv(kit.tube(_on_card(pts, r_cord), r_cord, "Prop_PlasticBlack", verts=4, name="lead_lod1"), "1")

    # The card as found: its own renderers, and where the hero card spawns.
    _export_with(kit, _card(kit))
    a = math.radians(CARD_ROT)
    face = (CARD_AT[0], CARD_AT[1], CARD_TOP)
    kit.anchor("card", face)
    kit.anchor("card_dir", (face[0], face[1], face[2] + 0.1))
    kit.anchor("card_up", (face[0] - 0.1 * math.sin(a), face[1] + 0.1 * math.cos(a), face[2]))

    kit.anchor("base", (0.0, 0.0, 0.0))
    kit.no_collider()
    kit.tag("phone_charge_set", "desk_top")
    kit.meta["lodDistances"] = [3.0, 8.0, 30.0]
    kit.meta["budget"] = [5000, 1400, 300]
    kit.meta["foundCard"] = ("renderers card_LOD0 (slab), card_LOD1 and card_LOD2 (face quad), hidden by the hand-off "
                             "presenter; "
                             "anchors card (face centre), card_dir / card_up (+0.1 m along its normal / toward its title "
                             "edge): Kit_PhoneChargeCard's face, face_dir, up")
    kit.meta["standIn"] = True
    kit.meta["printArt"] = PRINT_ART
