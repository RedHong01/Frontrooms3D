"""Kit_StairGuard_Flight: the well-side picket guard of one flight, rail at 0.91 m, newel posts (stage STAIR author 2026-11-10, package stairwell_walkable). Built in _struct_stair.guard_flight."""

import _run_b_common as B
import _struct_common as S
import _struct_stair as T

NAME = "Kit_StairGuard_Flight"
# KIT-LOD1 (2026-11-13, Red 11-13 00:31): the lower levels changed what a player reads at the switch (audit in
# W/structures_assets/kits/kit_lod1/audit). LOD1 rebuilt; LOD2 rebuilt.
LOD_LEVELS = {1: "q", 2: "q"}
SMOOTH_ANGLE = 40.0
BUDGET = (4000, 1200, 150)


def build(kit):
    B.levels(kit, T.guard_flight)
    T.guard_flight_meta(kit)
    S.finish(kit, (5.0, 12.0, 0.0), BUDGET, tags=("structures", "stair", "stairwell_walkable"))
    kit.meta["structures"] = "stairwell_walkable STAIR author 2026-11-10 (research/stairwell/80 section 6)"
