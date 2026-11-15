"""Kit_LateralFile_5 (structures_assets G3-a2 2026-11-10, P16 the SP3 file mezzanine; geometry in _struct_l0.lateral_file). 5 drawers, 0.914 x 0.457; origin the floor centre, front +Z; collider the body."""

import _run_b_common as B
import _struct_common as S
import _struct_l0 as L

NAME = 'Kit_LateralFile_5'
# KIT-LOD1 (2026-11-13, Red 11-13 00:31): the lower levels changed what a player reads at the switch (audit in
# W/structures_assets/kits/kit_lod1/audit). LOD1 rebuilt; LOD2 rebuilt.
LOD_LEVELS = {1: "q", 2: "q"}
SMOOTH_ANGLE = 40.0
BUDGET = (2200, 850, 110)
VARIANTS = {}
LEVEL = lambda kit, lv: L.lateral_file(kit, lv, drawers=5)


def build(kit):
    B.levels(kit, LEVEL)
    S.finish(kit, (4.0, 12.0, 45.0), BUDGET, tags=('structures', 'p16', 'file_mezzanine', 'cabinet'))
    L.meta(kit, service=0.7)
