"""Kit_StandpipeHoseValve: the 4 in standpipe stub with a 2-1/2 in angle hose valve (stage STAIR author 2026-11-10, package stairwell_walkable). Built in _struct_stair.standpipe_valve."""

import _run_b_common as B
import _struct_common as S
import _struct_stair as T

NAME = "Kit_StandpipeHoseValve"
# KIT-LOD1 (2026-11-13, Red 11-13 00:31): the lower levels changed what a player reads at the switch (audit in
# W/structures_assets/kits/kit_lod1/audit). LOD1 rebuilt; LOD2 rebuilt.
LOD_LEVELS = {1: "q", 2: "q"}
SMOOTH_ANGLE = 40.0
BUDGET = (4000, 1200, 200)


def build(kit):
    B.levels(kit, T.standpipe_valve)
    T.standpipe_meta(kit)
    S.finish(kit, (2.5, 8.0, 0.0), BUDGET, tags=("structures", "stair", "stairwell_walkable"))
    kit.meta["structures"] = "stairwell_walkable STAIR author 2026-11-10 (research/stairwell/80 section 6)"
