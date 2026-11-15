"""Kit_StairRail_Wall: the wall rail with extensions, returns and G1 brackets (stage STAIR author 2026-11-10, package stairwell_walkable). Built in _struct_stair.rail_wall."""

import _run_b_common as B
import _struct_common as S
import _struct_stair as T

NAME = "Kit_StairRail_Wall"
# SMALL-LOD (2026-11-13, Red 11-13 00:31: no level may change where a player sees it): LOD1 as before from 19.1 m (was 4), LOD2 as before from 30.5 m (was 10)
LOD_LEVELS = {1: "keep", 2: "keep"}
LOD_MOVE = (19.1, 30.5, 0.0)
SMOOTH_ANGLE = 40.0
BUDGET = (1800, 600, 90)


def build(kit):
    B.levels(kit, T.rail_wall)
    T.rail_wall_meta(kit)
    S.finish(kit, (4.0, 10.0, 0.0), BUDGET, tags=("structures", "stair", "stairwell_walkable"))
    kit.meta["structures"] = "stairwell_walkable STAIR author 2026-11-10 (research/stairwell/80 section 6)"
