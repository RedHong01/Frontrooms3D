"""Kit_TimeClockStation_OneIn: the time clock station with one card standing in IN (63's event) (structures G4-b 2026-11-10, package structures_run_service, 30_plan.md P20; 63 RN-SPINE, 6.1; LS119). Built in _struct_run."""

import _run_b_common as B
import _struct_run as R

NAME = "Kit_TimeClockStation_OneIn"
# KIT-LOD1 (2026-11-13, Red 11-13 00:31): the lower levels changed what a player reads at the switch (audit in
# W/structures_assets/kits/kit_lod1/audit). LOD1 rebuilt; LOD2 rebuilt.
LOD_LEVELS = {1: "q", 2: "q"}
SMOOTH_ANGLE = 35.0
BUDGET = (6000, 1800, 250)


def build(kit):
    B.levels(kit, lambda k, lv: R.time_clock(k, lv, one_in=True))
    R.time_clock_meta(kit)
    R.finish(kit, (6.0, 18.0, 60.0), BUDGET, tags=("structures", "run", "services", "p20"))
