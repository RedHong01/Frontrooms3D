"""Kit_RingBuoy: a 20 in ring life buoy, orange, its white grab line in four bights on four beckets, on a stainless wall bracket (structures G2-d 2026-11-10, package structures_pool_finish). Built in _struct_pool_finish.ring_buoy."""

import _run_b_common as B
import _struct_common as S
import _struct_pool_finish as F

NAME = "Kit_RingBuoy"
# SMALL-LOD (2026-11-13, Red 11-13 00:31: no level may change where a player sees it): LOD1 as before from 14.9 m (was 2.5), LOD2 as before from 34.3 m (was 9), no cull
LOD_LEVELS = {1: "keep", 2: "keep"}
LOD_MOVE = (14.9, 34.3, 0.0)
SMOOTH_ANGLE = 40.0
BUDGET = (7000, 1700, 650)


def build(kit):
    B.levels(kit, F.ring_buoy)
    kit.no_collider()
    kit.min_ceiling = 0.0
    S.finish(kit, F.DIST_SMALL, BUDGET, tags=("structures", "pool", "p15"))
