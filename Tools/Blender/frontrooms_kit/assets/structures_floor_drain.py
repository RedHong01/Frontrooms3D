"""Kit_FloorDrain: a deck drain: a 5 in chrome strainer with radial slots (structures G2-c 2026-11-10, package structures_pool_fittings). Built in _struct_pool.floor_drain."""

import _run_b_common as B
import _struct_common as S
import _struct_pool as P

NAME = "Kit_FloorDrain"
# KIT-LOD1 (2026-11-13, Red 11-13 00:31): the lower levels changed what a player reads at the switch (audit in
# W/structures_assets/kits/kit_lod1/audit). LOD1 rebuilt; LOD2 as before, shown from 0.8 % of the screen height (was 1.3 %).
LOD_LEVELS = {1: "q", 2: "keep"}
LOD_MOVE = (2, 10.94, 24)
SMOOTH_ANGLE = 40.0
BUDGET = (420, 150, 40)


def build(kit):
    B.levels(kit, P.floor_drain)
    kit.no_collider()
    kit.min_ceiling = 0.0
    S.finish(kit, P.DIST_SMALL, BUDGET, tags=("structures", "pool", "p11"))
