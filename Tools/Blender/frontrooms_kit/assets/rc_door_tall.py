"""RG7-DOORS (reception doors, 2026-11-22, pass 3: option A8): the 8 ft numbers of the Reception member's tall door.

NOT AN ASSET: no NAME and no build(). rc_door_leaf_tall*.py and rc_door_frame_tall.py import it. Main's D1.6 DA kit code
(interact_door_common / _da_common / _leaf_steel_da / _frame_steel_da, read only) is authored for the map's 2.1 m door: the
leaf top LEAF_Y1 2.095, the lining (opening) 2.098, the brush fins and the top channel line just under them. ``tall()``
sets those module numbers to the 8 ft door for the length of one build and puts them back after (the other kits built in the
same Blender process are untouched; the tall kits are built in a process of their own anyway).

The A8 door (journal 'RG7-DOORS PARENT NOTE 8FT + SIGHT ROW', 21:31): A's 6 x 34 in polished wired lite, dark bronze and lever
on an 8'0" leaf. Period numbers (K/research/D2_period.md; 10_research.md Part R): an 8'0" hollow-metal leaf in an 8'0"
frame opening (lining 2.438 m = 96 in), 3 mm head gap as the map's kit (leaf top 2.435), the 12 mm saddle and 3 mm under
the leaf as today (leaf 0.015-2.435, 2.420 m); a 10 in top rail from the leaf top to the lite cut-out (the trade measure;
Steelcraft-type leaves ask >= 6 in), so the cut-out top is 2.181, the visible glass top 2.1715 and the lite kit's
frame top 2.1905 (9.6 in of rail over the kit). The glass top clears every sight ray of FrontRooms3DGame.AutoStationSight
(16 m back crosses E1 at about 2.088 m; +10 mm inset = 2.098 < 2.1615).
"""

import contextlib

import interact_door_common as dc
import interact_door_da_common as da
import interact_door_lite_common as lite
import interact_door_leaf_steel_da as sda

IN = 0.0254
TALL_LEAF_Y1 = 2.435          # leaf top: 8'0" opening less the kit's 3 mm head gap
TALL_LINING_Y = 2.438         # the opening (head lining's soffit): 96 in
TALL_LINING_BACK_Y = TALL_LINING_Y + (dc.LINING_BACK_Y - dc.LINING_Y)
RAIL_TO_CUTOUT = 10 * IN      # 10 in top rail, leaf top to the lite cut-out (the glass blank)
TOP_A8 = round(TALL_LEAF_Y1 - RAIL_TO_CUTOUT - lite.POCKET, 4)     # visible glass top 2.1715
W6, H34 = 6 * IN, 34 * IN
FORM_A8 = lite.Form("RA8", "Reception 6 x 34 raised, 8 ft leaf", (0.5 - W6 / 2, 0.5 + W6 / 2, round(TOP_A8 - H34, 4), TOP_A8), break_safe=False)

_DY = TALL_LINING_Y - dc.LINING_Y     # 0.340: the 8 ft door's rise over the map's 2.1 m door


def _targets():
    """(module, attribute, tall value) for every number tall() changes."""
    fx = da.FIN_X
    return [
        (dc, "LEAF_Y1", TALL_LEAF_Y1), (da, "LEAF_Y1", TALL_LEAF_Y1),
        (dc, "LINING_Y", TALL_LINING_Y), (da, "LINING_Y", TALL_LINING_Y),
        (dc, "LINING_BACK_Y", TALL_LINING_BACK_Y), (da, "LINING_BACK_Y", TALL_LINING_BACK_Y),
        (dc, "CASING_TOP", TALL_LINING_Y + dc.CASING_U),
        (da, "HINGE_SEAL", ((-fx, 0.012, da.LINING_Z_H), (fx, TALL_LINING_Y, da.STILE_APEX_Z + 0.001))),
        (da, "LATCH_FIN", ((-fx, 0.011, 0.994), (fx, TALL_LINING_Y, da.LINING_Z_L))),
        (da, "HEAD_FIN", ((-fx, da.HEAD_FIN[0][1] + _DY, 0.0), (fx, TALL_LINING_Y, da.LINING_Z_L))),
        (sda, "CHANNEL", (sda.CHANNEL[0], sda.CHANNEL[1] + _DY)),
    ]


@contextlib.contextmanager
def tall():
    """The 8 ft door's numbers in main's DA modules for one build; restored after, whatever happens."""
    saved = [(m, a, getattr(m, a)) for m, a, _ in _targets()]
    try:
        for m, a, v in _targets():
            setattr(m, a, v)
        assert da.HEAD_FIN[0][1] < da.LEAF_Y1 < da.LINING_Y, "head fin overlaps the shut leaf, under the lining"
        yield
    finally:
        for m, a, v in saved:
            setattr(m, a, v)


def tall_meta(kit):
    kit.meta["doorHeight"] = {"opening": TALL_LINING_Y, "leafY": [da.LEAF_Y0, TALL_LEAF_Y1], "railToCutout": round(RAIL_TO_CUTOUT, 4),
                              "note": "RG7 option A8: an 8'0\" door (the map carves the opening to 2.438 m for the reception doors on that pick)"}
    kit.tag("tall_door")
