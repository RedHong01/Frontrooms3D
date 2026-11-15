"""Kit_OpenShelfFile (structures_assets G3-a2 2026-11-10, P16 the SP3 file mezzanine; geometry in _struct_l0.open_shelf_file). HERO at 0.35 m. 0.914 x 0.305 x 2.134, origin the floor centre, front +Z (the folders' tab edges); collider the body."""

import _run_b_common as B
import _struct_common as S
import _struct_l0 as L

NAME = 'Kit_OpenShelfFile'
# KIT-LOD1 (2026-11-13, Red 11-13 00:31): the lower levels changed what a player reads at the switch (audit in
# W/structures_assets/kits/kit_lod1/audit). LOD1 rebuilt; LOD2 rebuilt.
LOD_LEVELS = {1: "q", 2: "q"}
SMOOTH_ANGLE = 40.0
BUDGET = (4500, 1800, 250)
VARIANTS = {}
LEVEL = lambda kit, lv: L.open_shelf_file(kit, lv)


def build(kit):
    B.levels(kit, LEVEL)
    S.finish(kit, (5.0, 15.0, 60.0), BUDGET, tags=('structures', 'p16', 'file_mezzanine', 'shelving', 'hero'))
    L.meta(kit)
