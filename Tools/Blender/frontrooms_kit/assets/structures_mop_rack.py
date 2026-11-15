"""Kit_MopRack: a 36 in stainless mop and broom holder shelf at 1.55 m with four cam holders and three hooks: two wet mops, a corn broom, a squeegee, a rag (structures G4-b 2026-11-10, package structures_run_service, 30_plan.md P20; 63 3.2 RN-JAN; LS103). Built in _struct_run."""

import _run_b_common as B
import _struct_run as R

NAME = "Kit_MopRack"
# KIT-LOD1 (2026-11-13, Red 11-13 00:31): the lower levels changed what a player reads at the switch (audit in
# W/structures_assets/kits/kit_lod1/audit). LOD1 rebuilt; LOD2 rebuilt.
LOD_LEVELS = {1: "q", 2: "q"}
SMOOTH_ANGLE = 35.0
BUDGET = (3000, 1100, 150)


def build(kit):
    B.levels(kit, lambda k, lv: R.mop_rack(k, lv))
    R.mop_rack_meta(kit)
    R.finish(kit, (5.0, 15.0, 50.0), BUDGET, tags=("structures", "run", "closet", "p20"))
