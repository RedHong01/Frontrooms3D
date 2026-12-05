"""Kit_PhoneTransformer: the plug-in wall transformer of the charging set (player_phone.md section 6; game visual).

A 1990 class 2 plug-in transformer (R1: the MicroTAC II desk charger ran from a separate plug-in transformer): a black
moulded block 58 x 44 x 70 mm, two flat brass blades (US 1-15P, the wider one polarised) a third of the way down its back,
moulded ribs on the front, an off-white rating label on the left side (30 x 26 mm, slot Print_PhoneXfLabel, UV 0-1 over
the label, u to the reader's right with the transformer upright: HALVERSON, CLASS 2 TRANSFORMER, 120V AC 60Hz in
condensed caps in a rule frame; closeup_brief.md 2.5, a stand-in until the graphic line's art), the lead leaving the
bottom through a strain relief (anchor "cord_out"; the runtime draws the lead to the cradle).

ORIGIN: the receptacle face centre the blades go into; the back face lies on y = 0 and the blades run into +Y; front
to -Y. Docked, FrontRoomsPhoneCharger puts the origin on an outlet's receptacle face (Kit_Outlet* anchors face_top /
face_bottom) with the kit's +Y into the wall. No collider.
"""

import kitlib
import _phone_common as pc

NAME = "Kit_PhoneTransformer"
LODS = None
SMOOTH_ANGLE = 40.0

BODY = "Prop_PlasticBlack"
LABEL = "Print_PhoneXfLabel"             # the rating label's print (Resources/Print/PhoneCard/phone_xf_label, 480 x 416)
BODY_SIZE = (0.058, 0.044, 0.070)
BODY_C = (0.0, -0.022, -0.015)          # back on y = 0, from 50 mm under the receptacle centre to 20 mm over it


def register():
    """The label print's slot (Unity: Resources/Surfaces/Print_PhoneXfLabel.mat; the colour is the preview's)."""
    kitlib.register_slot(LABEL, colour=(0.62, 0.60, 0.53), roughness=0.65)


def build_parts(kit):
    lv = pc.lv
    register()
    lv(kit.box(BODY_SIZE, BODY_C, BODY, bevel=0.0040, segments=3, name="body"), "0")
    lv(kit.box(BODY_SIZE, BODY_C, BODY, bevel=0.0035, segments=1, name="body_lod12"), "12")
    # Blades: 1.5 mm thick, 15.9 mm long, 6.35 / 7.9 mm wide, 12.7 mm apart.
    for x, w in ((-0.00635, 0.00635), (0.00635, 0.0079)):
        lv(kit.box((0.0015, 0.0159, w), (x, 0.0080, 0.0), "Prop_Brass", bevel=0.0003, segments=1, name="blade"), "01")
    # Moulded ribs on the front, the rating label on the left side.
    for k in range(5):
        kit.box((0.040, 0.0016, 0.0018), (0.0, -0.0446, -0.030 - k * 0.0045), BODY, bevel=0.0005, segments=1, name="rib")
    # (its own print, not Prop_Label: the office's label atlas, whose cells all carry other words; decal UVs 0-1 over
    # the quad, u toward -Y = the reader's right facing the label, v up)
    lv(kit.quad(0.030, 0.026, (-BODY_SIZE[0] / 2 - 0.0002, -0.022, -0.016), LABEL, facing="-x", name="label",
                uv="decal"), "01")
    # The strain relief under the body.
    relief = (0.0, -0.024, -0.050 - 0.0060)
    lv(kit.cylinder(0.0042, 0.0120, relief, BODY, verts=16, bevel=0.0010, segments=2, radius_top=0.0052, name="relief"),
       "0")
    lv(kit.cylinder(0.0042, 0.0120, relief, BODY, verts=8, bevel=0.0, radius_top=0.0052, name="relief_lod1"), "1")
    return {"cord_out": (0.0, -0.024, -0.0625)}


def build(kit):
    pc.register()
    for name, pos in build_parts(kit).items():
        kit.anchor(name, pos)
    kit.anchor("base", (0.0, 0.0, 0.0))
    kit.no_collider()
    kit.tag("phone_transformer")
    kit.meta["lodDistances"] = [1.5, 4.0, 16.0]
    kit.meta["budget"] = [1500, 400, 100]
    kit.meta["standIn"] = True
    kit.meta["printArt"] = ("STAND-IN rating label (TeX Gyre Heros Condensed) until \u5e73\u9762\u89c6\u89c9 delivers: "
                            "structures_assets/kits/player_phone/research/closeup/closeup_brief.md")
