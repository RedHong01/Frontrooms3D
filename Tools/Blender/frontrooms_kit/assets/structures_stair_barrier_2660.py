"""Kit_StairBarrier_2660: the ADAAG 4.4.2 headroom barrier under flight 1 (stage STAIR author 2026-11-10, package stairwell_walkable). Built in _struct_stair.barrier."""

import _run_b_common as B
import _struct_common as S
import _struct_stair as T

NAME = "Kit_StairBarrier_2660"
# SMALL-LOD (2026-11-13, Red 11-13 00:31: no level may change where a player sees it): LOD1 as before from 29.8 m (was 4; the shaft is under 7 m), LOD2 = the old LOD1
LOD_LEVELS = {1: "keep", 2: "old1"}
LOD_MOVE = (29.8, 30.0, 0.0)
SMOOTH_ANGLE = 40.0
BUDGET = (900, 300, 60)


def build(kit):
    B.levels(kit, T.barrier)
    T.small_meta(kit)
    S.finish(kit, (4.0, 10.0, 0.0), BUDGET, tags=("structures", "stair", "stairwell_walkable"))
    kit.meta["structures"] = "stairwell_walkable STAIR author 2026-11-10 (research/stairwell/80 section 6)"
