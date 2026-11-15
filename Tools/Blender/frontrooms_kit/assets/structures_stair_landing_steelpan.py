"""Kit_StairLanding_SteelPan: the pan landing 2.66 x 1.57: fill, pan, C10 header nosing, C6 joists, wall angle (stage STAIR author 2026-11-10, package stairwell_walkable). Built in _struct_stair.landing."""

import _run_b_common as B
import _struct_common as S
import _struct_stair as T

NAME = "Kit_StairLanding_SteelPan"
# KIT-LOD1 (2026-11-13, Red 11-13 00:31): the lower levels changed what a player reads at the switch (audit in
# W/structures_assets/kits/kit_lod1/audit). LOD1 as before, shown from 17.0 % of the screen height (was 21.3 %); LOD2 rebuilt.
LOD_LEVELS = {1: "keep", 2: "q"}
LOD_MOVE = (10, 18, 0)
SMOOTH_ANGLE = 40.0
BUDGET = (1800, 600, 100)


def build(kit):
    B.levels(kit, T.landing)
    T.landing_meta(kit)
    S.finish(kit, (8.0, 18.0, 0.0), BUDGET, tags=("structures", "stair", "stairwell_walkable"))
    kit.meta["structures"] = "stairwell_walkable STAIR author 2026-11-10 (research/stairwell/80 section 6)"
