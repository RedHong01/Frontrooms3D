"""Kit_RecordsCarton_Stack5 (structures_assets G3-a2 2026-11-10, P16 the SP3 file mezzanine; geometry in _struct_l0.records_carton). Columns of three and two; colliders per column."""

import _run_b_common as B
import _struct_common as S
import _struct_l0 as L

NAME = 'Kit_RecordsCarton_Stack5'
# KIT-LOD1 (2026-11-13, Red 11-13 00:31): the lower levels changed what a player reads at the switch (audit in
# W/structures_assets/kits/kit_lod1/audit). LOD1 as before, shown from 8.5 % of the screen height (was 16.5 %).
LOD_LEVELS = {1: "keep", 2: "keep"}
LOD_MOVE = (5.86, 9, 35)
SMOOTH_ANGLE = 40.0
BUDGET = (2000, 700, 150)
VARIANTS = {}
LEVEL = lambda kit, lv: L.records_carton(kit, lv, mode='stack5')


def build(kit):
    B.levels(kit, LEVEL)
    S.finish(kit, (3.0, 9.0, 35.0), BUDGET, tags=('structures', 'p16', 'file_mezzanine', 'clutter', 'carton'))
    L.meta(kit)
