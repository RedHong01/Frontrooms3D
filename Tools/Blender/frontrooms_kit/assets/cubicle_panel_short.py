"""Freestanding 1990s systems-furniture partition panel, 30" wide x 54" tall:
the narrow filler/return panel of a cubicle island (same family as
Kit_CubiclePanel; see cubicle_panel.py for construction and reference).

Real-world size: 0.762 m wide, 1.52 m tall, 64 mm thick. Fabric on both
faces inside a rounded putty top cap and vertical end trims with slotted
standards, dark 100 mm base rail on two levelling glides. Both faces (-Y and
+Y) are identical. No pile entry (§5.3).
"""

from cubicle_panel import build_panel

NAME = "Kit_CubiclePanelShort"
# KIT-LOD1 (2026-11-13, Red 11-13 00:31): the decimated LOD1 relit the panel's fabric and trims at the switch (in the map's
# Office walk at lodBias 1: 7-59 px a panel at 9.7 m, still 11-41 px with the switch moved to 12 m). LOD1 rebuilt from this
# module's own parts at its switch quality (kitlod.py): the panel draws as LOD0 to its cull; distances as before.
LOD_LEVELS = {1: "q"}
LOD1 = 0.45


def build(kit):
    build_panel(kit, 0.762)
