"""RG7-DOORS (reception doors, 2026-11-22): shared numbers and the leaf builder of the Reception door member.

NOT AN ASSET: no NAME and no build(). The rc_* asset modules import it. It reuses main's D1.6 DA kit code read-only
(interact_door_leaf_steel_da.build_steel, interact_door_lite_common.add_lite / lite_meta / assert_lite,
interact_door_da_common.leaf_anchors / lod_meta): the leaf is the map's 1.0 x 2.1 m double-acting hollow-metal leaf
(drop-in: the map worker's EdgeKind.Door builds exactly this opening), with its own vision lite, paint and lock anchors.

Design (K/research/D1_today.md, D2_period.md; the build stage's options):
* A (REC candidate) Kit_DoorLeaf_Reception_DA: a 6 x 34 in narrow lite of polished wired glass, centred on the leaf so it
  sits on the room's axis x 7.5, glass top 2.010 m so the lit EXIT sign shows whole from the start door (the sign's line
  crosses E1 at 1.90-2.01 m; D1 2.3); leaf painted the frame's dark bronze (Prop_SteelBrown).
* B Kit_DoorLeaf_ReceptionSlot_DA: the EXIT's own rated 4 x 25 in slot at the trade height (glass 1.270-1.905), centred.
* C Kit_DoorLeaf_ReceptionAlmond_DA (VARIANT of A): the same lite in almond enamel (Door_Enamel, the map's locked-door
  almond) with square ("Georgian") wire.
Every lite: 204 / 100 sq in, glass slot Glass_WiredBalanced (the office glass's balanced B + the 12.5 mm wire), NO
inspect block (the panel is decoration with no state: no PEEK, no BREAK GLASS; 教程设计 15:09), liteNoPassage true
(the leaf collider stays one solid box; a lite is never a window, A42).

Frame: door root D as the D1.6 kit (origin = the pivot axis at the hinge jamb, +Z along the opening, +X = face S).
Placement rule of this member: face S = the Level 0 (secure) side, which carries the lite kit's six screws (the
removable stop is screwed from the secure side, D2 2.3); face P = the reception (station) side, which carries the key
cylinder (anchor cylinder_p) on the locked row.
"""

import random

import kitlib

import interact_door_common as dc
import interact_door_da_common as da
import interact_door_lite_common as lite
import interact_door_leaf_steel_da as sda

PAINT_BRONZE = "Prop_SteelBrown"            # the station frames' dark bronze (#3B2E25), the leaf painted to match
PAINT_ALMOND = "Door_Enamel"                 # the map's locked-door almond (L0-K)
GLASS = "Glass_WiredBalanced"                # office glass B (Red 0zk) + the wire, 45 deg diamond
GLASS_SQUARE = "Glass_WiredBalancedSquare"   # the same, 0 deg square ("Georgian") wire
kitlib.register_slot(GLASS, (0.80, 0.85, 0.83), 0.05, 0.0)
kitlib.register_slot(GLASS_SQUARE, (0.80, 0.85, 0.83), 0.05, 0.0)
kitlib.register_slot(PAINT_ALMOND, (0.610, 0.558, 0.434), 0.5, 0.0)

IN = 0.0254
LATCH_LINE_Y = 0.9365        # the mortise latch and the lever's spindle (36.9 in)
KEYHOLE_Y = 1.000            # the key cylinder (2-1/2 in above the lever); today's keyhole height, kept for the door shot
LOCK_Z = 0.920               # 75 mm in from the latch end (L0-K's line)

# Forms (visible glass rect in the door root: z0, z1, y0, y1). break_safe False: these lites sit on the leaf's centre, inside
# the D1.6 door-break cassette window (Z >= 0.600 from the hinge); the member's own break base moves its window (rc hand-over).
W6, H34 = 6 * IN, 34 * IN
W4, H25 = 4 * IN, 25 * IN
TOP_A = 2.010
FORM_A = lite.Form("RA", "Reception 6 x 34 raised", (0.5 - W6 / 2, 0.5 + W6 / 2, TOP_A - H34, TOP_A), break_safe=False)
FORM_B = lite.Form("RB", "Reception 4 x 25 rated slot", (0.5 - W4 / 2, 0.5 + W4 / 2, 1.2700, 1.9050), break_safe=False)


def build_leaf(kit, form, module, seed=41290):
    """The DA leaf with the form's lite, every LOD (main's build_steel), painted PAINT_BRONZE, glass GLASS."""
    sda.ENAMEL = PAINT_BRONZE          # build_steel reads the module global at call time
    lite.GLASS_SLOT = GLASS
    rng = random.Random(seed)
    lrng = random.Random(seed + 5)
    sda.build_steel(kit, rng, extra=lambda k, lv, c: lite.add_lite(k, lv, c, PAINT_BRONZE, "steel", lrng, "Prop_Chrome", form=form))
    lite.lite_meta(kit, "steel", form=form)
    kit.meta["liteAsserts"] = lite.assert_lite(kit, "steel", form=form)
    meta(kit, module, form)


def meta(kit, module, form):
    da.leaf_anchors(kit, locked=True, sign_yz=(2.060, 0.500))
    for tag, sx in (("s", 1), ("p", -1)):
        dc.anchor(kit, "rose_" + tag, sx * da.LEAF_X, LATCH_LINE_Y, LOCK_Z)
        dc.anchor(kit, "cylinder_" + tag, sx * da.LEAF_X, KEYHOLE_Y, LOCK_Z)
    # No state on the panel (教程设计 15:09; D1 4): the D1.6 lite_meta's PEEK block goes; the glass is decoration.
    kit.meta.pop("inspect", None)
    kit.meta["liteNoPassage"] = True
    kit.meta["liteNote"] = ("reception door lite (RG7-DOORS): 1/4 in polished wired glass, Glass_WiredBalanced (office glass B + wire); "
                            "NO inspect block (no PEEK, no BREAK GLASS: decoration with no state); liteNoPassage: never a window, the "
                            "map's leaf collider stays one solid box (A42), the player's sight passes inside liteRect inset 10 mm "
                            "(FrontRoomsDoorLite.PassesPlayerSight), the Relay's never")
    kit.meta["member"] = "Reception"
    kit.meta["faces"] = "S = Level 0 (secure) side: lite screws; P = reception (station) side: key cylinder on the locked row"
    kit.meta["liteTopRail"] = round(da.LEAF_Y1 - (form.rect[3] + lite.FRAME_FACE), 4)
    kit.no_collider()
    kit.tag("interactable", "door", "door_leaf", "reception", "door_type_hollow_metal", "locked", "double_acting", "lite_no_passage")
    kit.meta["doorType"] = "hollow_metal"
    da.lod_meta(kit, module)
